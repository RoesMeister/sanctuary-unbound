#include "charanim.h"

#include "fmt/fs.h"
#include "video.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const AnimData *s_animdata;

void charanim_set_animdata(const AnimData *ad)
{
    s_animdata = ad;
}

/* Legbreak RN legs, three armour weights x eight weapons. Compare the
   actual decoded file's source bytes only at load time, never per frame. */
static int known_run_legs(const uint8_t *data, size_t size)
{
    static const uint32_t ids[] = {
        0x73e574a8u, 0x1fa2da85u, 0x49c8e1a7u, 0x4e6ceea4u,
        0x922ccfcdu, 0x2e685617u, 0xee974e5eu, 0x7d39530fu,
        0x2037880du, 0xe451c18cu, 0x9ed86892u, 0xf90cf10bu,
        0x5d2116ceu, 0xb35007c1u, 0xf53f7dacu, 0x4670ba0du,
        0x6c26f79cu, 0xe66cfd48u, 0x7bdb1de2u, 0x35aea466u,
        0xba14b7bau, 0x9b368dc0u, 0xac96f796u, 0xf67adf08u,
    };
    uint32_t id = 2166136261u;
    for (size_t i = 0; i < size; ++i)
        id = (id ^ data[i]) * 16777619u;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i)
        if (ids[i] == id)
            return 1;
    return 0;
}

/* Un DCC; si al lado hay una versión editada (.d2rw: los cuadros en crudo,
   el formato de `d2fmt raw`; no viene en el paquete), esa; si no está el
   DCC, el DC6 del mismo nombre (Tyrael tiene sus piezas en DC6) */
static int load_sprite(Sprite *s, const char *path, int *run_match)
{
    size_t n, len = strlen(path);
    if (len > 4 && len < 252 && strcmp(path + len - 4, ".dcc") == 0) {
        char edited[256];
        snprintf(edited, sizeof edited, "%.*s.d2rw", (int)(len - 4), path);
        uint8_t *e = fs_read(edited, &n);
        if (e) {
            int r = raw_load(e, n, s);
            free(e);
            if (r == 0)
                return 0;
            fprintf(stderr, "Cannot read %s, using original\n", edited);
        }
    }
    uint8_t *d = fs_read(path, &n);
    int dc6 = 0;
    if (!d && len > 4 && len < 252 && strcmp(path + len - 4, ".dcc") == 0) {
        char alt[256];
        snprintf(alt, sizeof alt, "%.*s.dc6", (int)(len - 4), path);
        d = fs_read(alt, &n);
        dc6 = d != NULL;
    }
    if (!d)
        return -1;
    int r = dc6 ? dc6_load(d, n, s) : dcc_load(d, n, s);
    if (run_match && !dc6 && r == 0 && s->frames_per_dir == 8)
        *run_match = known_run_legs(d, n);
    free(d);
    return r;
}

/* Algunos archivos del juego no respetan el nombre esperado (por ejemplo el
   torso de la pícara se llama "rglglit..." dentro de la carpeta "tr"). Si
   el nombre exacto no existe, se busca en la carpeta de la capa un DCC del
   mismo modo y clase de arma. */
static int load_layer_fallback(Sprite *s, const char *dir, const char *suffix, int *run_match)
{
    char found[256] = "";
    if (fs_find(dir, suffix, found, sizeof found) != 0)
        return -1;
    return load_sprite(s, found, run_match);
}

int charanim_load(CharAnim *a, const CharLook *look, const char *mode, const char *wclass)
{
    if (charanim_load_meta(a, look, mode, wclass) != 0)
        return -1;
    charanim_load_layers(a, look);
    return 0;
}

int charanim_load_meta(CharAnim *a, const CharLook *look, const char *mode, const char *wclass)
{
    memset(a, 0, sizeof *a);
    const char *base = look->base[0] ? look->base : "chars";
    char path[256];
    snprintf(path, sizeof path, "data/global/%s/%s/cof/%s%s%s.cof", base, look->token, look->token, mode, wclass);
    size_t n;
    uint8_t *d = fs_read(path, &n);
    /* Algunos monstruos tienen ciertos modos solo sin arma ("hth"): los
       cabra del Clan Lunar usan "2hs" pero mueren con "hth" (si no, quedaban
       quietos al morir), y los esqueletos bloquean y hacen el segundo ataque
       con "hth" */
    if (!d && strcmp(wclass, "hth") != 0 && strcmp(base, "chars") != 0) {
        wclass = "hth";
        snprintf(path, sizeof path, "data/global/%s/%s/cof/%s%s%s.cof", base, look->token, look->token, mode, wclass);
        d = fs_read(path, &n);
    }
    if (!d || cof_load(d, n, &a->cof) != 0) {
        free(d);
        return -1;
    }
    free(d);
    snprintf(a->mode, sizeof a->mode, "%s", mode);
    snprintf(a->wclass, sizeof a->wclass, "%s", wclass);

    /* Efecto de dibujo del COF de las capas transparentes */
    static const int8_t k_effect_blend[] = { BLEND_25, BLEND_50, BLEND_75, BLEND_ADD, BLEND_MUL };
    for (int i = 0; i < a->cof.num_layers; i++) {
        const CofLayer *l = &a->cof.layers[i];
        if (l->transparent && l->component < COMP_COUNT)
            a->blend[l->component] =
                (int8_t)(1 + (l->draw_effect < sizeof k_effect_blend ? k_effect_blend[l->draw_effect] : BLEND_50));
    }

    a->speed = 256;
    a->hit_frame = a->cof.frames_per_dir / 2;
    if (s_animdata) {
        char name[16];
        snprintf(name, sizeof name, "%s%s%s", look->token, mode, wclass);
        const AnimRecord *rec = animdata_find(s_animdata, name);
        if (rec) {
            a->speed = rec->speed;
            for (int f = 0; f < rec->frames_per_dir && f < (int)sizeof rec->events; f++)
                if (rec->events[f] == 1) {
                    a->hit_frame = f;
                    break;
                }
        }
    }
    a->ok = 1;
    return 0;
}

void charanim_load_layers(CharAnim *a, const CharLook *look)
{
    a->legbreak_run = 0;
    if (!a->ok)
        return;
    const char *base = look->base[0] ? look->base : "chars", *mode = a->mode;
    char path[256];
    for (int i = 0; i < a->cof.num_layers; i++) {
        const CofLayer *l = &a->cof.layers[i];
        const char *part = look->part[l->component];
        if (!part[0])
            continue;
        const char *comp = k_comp_names[l->component];
        snprintf(path, sizeof path, "data/global/%s/%s/%s/%s%s%s%s%s.dcc", base, look->token, comp,
                 look->token, comp, part, mode, l->weapon_class);
        int *run_match = l->component == COMP_LG && !strcmp(mode, "rn") &&
            !strcmp(look->token, "wk") && !strcmp(base, "chars") ? &a->legbreak_run : NULL;
        if (load_sprite(&a->layer[l->component], path, run_match) == 0)
            continue;
        /* El torso de la Valquiria al caminar se llama "...wkhth.dcc" en vez
           de "...wlhth.dcc" */
        if (strcmp(mode, "wl") == 0) {
            char alt[256];
            snprintf(alt, sizeof alt, "data/global/%s/%s/%s/%s%s%swk%s.dcc", base, look->token, comp, look->token,
                     comp, part, l->weapon_class);
            if (load_sprite(&a->layer[l->component], alt, NULL) == 0)
                continue;
        }
        /* Las manos, el escudo y el casco: la misma pieza con otra clase de
           arma, o nada. Antes se tomaba cualquier archivo de la carpeta con
           ese modo, que podía ser otro objeto distinto en cada modo (se veía
           un escudo al caminar y otro al correr). */
        if (l->component == COMP_RH || l->component == COMP_LH || l->component == COMP_SH ||
            l->component == COMP_HD) {
            static const char *const classes[] = { "hth", "1hs", "1ht", "2hs", "2ht", "stf", "bow", "xbw", "ht1", "ht2" };
            int ok = 0;
            for (unsigned k = 0; k < sizeof classes / sizeof classes[0] && !ok; k++) {
                snprintf(path, sizeof path, "data/global/%s/%s/%s/%s%s%s%s%s.dcc", base, look->token, comp,
                         look->token, comp, part, mode, classes[k]);
                ok = load_sprite(&a->layer[l->component], path, NULL) == 0;
            }
            continue;
        }
        char dir[192], suffix[16];
        snprintf(dir, sizeof dir, "data/global/%s/%s/%s", base, look->token, comp);
        snprintf(suffix, sizeof suffix, "%s%s.dcc", mode, l->weapon_class);
        if (load_layer_fallback(&a->layer[l->component], dir, suffix, run_match) != 0)
            fprintf(stderr, "Missing %s\n", path);
    }
}

void charanim_free(CharAnim *a)
{
    for (int i = 0; i < COMP_COUNT; i++)
        sprite_free(&a->layer[i]);
    cof_free(&a->cof);
    memset(a, 0, sizeof *a);
}

int charanim_frames(const CharAnim *a)
{
    return a->ok ? a->cof.frames_per_dir : 1;
}

int charanim_dirs(const CharAnim *a)
{
    return a->ok ? a->cof.directions : 1;
}

/* Dirección en el orden de los DCC, girando en sentido horario desde el sur */
static const uint8_t k_dcc16[16] = { 4, 8, 0, 9, 5, 10, 1, 11, 6, 12, 2, 13, 7, 14, 3, 15 };
static const uint8_t k_dcc8[8] = { 4, 0, 5, 1, 6, 2, 7, 3 };

/* Reduce la dirección de 16 sectores a la cantidad que tiene el archivo */
static int reduce_sector(int sector, int dirs)
{
    if (dirs >= 16)
        return sector;
    int step = 16 / dirs;
    return ((sector + step / 2) / step) % dirs;
}

static int dcc_dir(int sector, int dirs)
{
    if (dirs == 16)
        return k_dcc16[sector];
    if (dirs == 8)
        return k_dcc8[reduce_sector(sector, 8)];
    return dirs > 1 ? reduce_sector(sector, dirs) : 0;
}

void charanim_draw(const CharAnim *a, int sector, int frame, int x, int y)
{
    charanim_draw_tint(a, sector, frame, x, y, NULL);
}

void charanim_draw_ghost(const CharAnim *a, int sector, int frame, int x, int y, unsigned mask, int mode)
{
    if (!a->ok)
        return;
    const Cof *c = &a->cof;
    sector = ((sector % 16) + 16) % 16;
    int cof_dir = reduce_sector(sector, c->directions);
    frame = ((frame % c->frames_per_dir) + c->frames_per_dir) % c->frames_per_dir;
    const uint8_t *order = &c->priority[(cof_dir * c->frames_per_dir + frame) * c->num_layers];
    for (int i = 0; i < c->num_layers; i++) {
        int comp = order[i];
        if (comp >= COMP_COUNT || !a->layer[comp].frames || !((mask >> comp) & 1u))
            continue;
        const Sprite *s = &a->layer[comp];
        const SpriteFrame *fr = sprite_frame(s, dcc_dir(sector, s->directions), frame < s->frames_per_dir ? frame : 0);
        fb_blit_blend_spans(fr->pixels, fr->spans, fr->width, fr->height, x + fr->off_x, y + fr->off_y, mode);
    }
}

void charanim_draw_tint(const CharAnim *a, int sector, int frame, int x, int y, const uint8_t *lut)
{
    charanim_draw_over(a, NULL, sector, frame, x, y, lut);
}

static void draw_layers(const CharAnim *a, const CharAnim *over, int sector, int frame, int x, int y,
                        const uint8_t *lut, const uint8_t *const *layer_tints)
{
    if (!a->ok)
        return;
    const Cof *c = &a->cof;
    sector = ((sector % 16) + 16) % 16;
    int cof_dir = reduce_sector(sector, c->directions);
    frame = ((frame % c->frames_per_dir) + c->frames_per_dir) % c->frames_per_dir;

    const uint8_t *order = &c->priority[(cof_dir * c->frames_per_dir + frame) * c->num_layers];
    for (int i = 0; i < c->num_layers; i++) {
        int comp = order[i];
        if (comp >= COMP_COUNT)
            continue;
        const Sprite *s = over && over->ok && over->layer[comp].frames ? &over->layer[comp] : &a->layer[comp];
        if (!s->frames)
            continue;
        int d = dcc_dir(sector, s->directions);
        int f = frame < s->frames_per_dir ? frame : 0;
        const SpriteFrame *fr = sprite_frame(s, d, f);
        const uint8_t *tint = layer_tints ? layer_tints[comp] : lut;
        if (a->blend[comp])
            fb_blit_blend_spans(fr->pixels, fr->spans, fr->width, fr->height, x + fr->off_x, y + fr->off_y,
                                a->blend[comp] - 1);
        else if (tint)
            fb_blit_remap_spans(fr->pixels, fr->spans, fr->width, fr->height, x + fr->off_x, y + fr->off_y, tint);
        else
            fb_blit_spans(fr->pixels, fr->spans, fr->width, fr->height, x + fr->off_x, y + fr->off_y);
    }
}

void charanim_draw_over(const CharAnim *a, const CharAnim *over, int sector, int frame, int x, int y, const uint8_t *lut)
{
    draw_layers(a, over, sector, frame, x, y, lut, NULL);
}

void charanim_draw_layers_tinted(const CharAnim *a, int sector, int frame, int x, int y,
                                const uint8_t *const layer_tints[COMP_COUNT])
{
    draw_layers(a, NULL, sector, frame, x, y, NULL, layer_tints);
}


/* Rebuilt for each view. Ground coordinates are already camera-relative. */
static struct { int x,y,r; } shadow_sources[48];
static int shadow_count;
void charanim_shadow_begin(void) { shadow_count=0; }
void charanim_shadow_source(int x,int y,int radius)
{
    if (shadow_count>=48 || radius<=0) return;
    shadow_sources[shadow_count].x=x;
    shadow_sources[shadow_count].y=y;
    shadow_sources[shadow_count++].r=radius;
}

/* Project only the COF layers marked as casting shadows. Union the opaque
   pixels before shading so stacked equipment does not darken the body twice. */
void charanim_shadow(const CharAnim *a, int sector, int frame, int x, int y, int size)
{
    if (s_atmosphere == FX_FAST || !a || !a->ok || (size < 18 && s_atmosphere == FX_CLASSIC)) {
        fb_shade_ellipse(x,y,size,size == 18 ? 8 : 6,14);
        return;
    }
    if (a->cof.frames_per_dir) frame %= a->cof.frames_per_dir;
    float shear=-.50f, slope=.33f;
    if (s_atmosphere==FX_ENHANCED) {
        float total=0,xx=0,yy=0;
        for (int i=0;i<shadow_count;i++) {
            float dx=x-shadow_sources[i].x,dy=y-shadow_sources[i].y,r=shadow_sources[i].r;
            float d2=dx*dx+dy*dy*2;
            if (d2>=r*r) continue;
            float w=1.f-d2/(r*r);
            w*=w;
            float scale=w/sqrtf(36.f*36.f+d2);
            xx+=dx*scale; yy+=dy*scale; total+=w;
        }
        shear=(shear*.60f+xx*.65f)/(.60f+total);
        slope=(slope*.60f-yy*.50f)/(.60f+total);
    }
    enum { W = 320, H = 192 };
    static uint8_t mask[H][W];
    int lo[H], hi[H], first=H, last = -1;
    for (int j=0; j<H; ++j) { lo[j]=W; hi[j]=-1; }
    for (int i=0; i<a->cof.num_layers; ++i) {
        const CofLayer *l = &a->cof.layers[i];
        if (!l->shadow || l->component >= COMP_COUNT) continue;
        const Sprite *sp = &a->layer[l->component];
        if (!sp->frames || !sp->directions || !sp->frames_per_dir) continue;
        const SpriteFrame *fr = sprite_frame(sp, dcc_dir((sector%16+16)%16,sp->directions),
                                             (unsigned)frame < (unsigned)sp->frames_per_dir ? frame : 0);
        if (!fr || !fr->pixels) continue;
        for (int v=0; v<fr->height; ++v) {
            int height = -fr->off_y-v, j = H/2+(int)lroundf(height*slope);
            if (height<0 || (unsigned)j>=H) continue;
            const uint8_t *row = fr->pixels+v*fr->width;
            int base = W/2+fr->off_x+(int)lroundf(height*shear);
            for (int u=0; u<fr->width; ++u) {
                int col=base+u;
                if (!row[u] || (unsigned)col>=W) continue;
                mask[j][col]=1;
                if (col<lo[j]) lo[j]=col;
                if (col>hi[j]) hi[j]=col;
                if (j>last) last=j;
                if (j<first) first=j;
            }
        }
    }
    if (last<0) { fb_shade_ellipse(x,y,size,6,17); return; }
    /* Filter the union once. Coalesce equal levels before touching the framebuffer. */
    for (int j=first-1;j<=last+1;j++) {
        if ((unsigned)j>=H) continue;
        int a=lo[j],b=hi[j];
        if (j>0) { if (lo[j-1]<a) a=lo[j-1]; if (hi[j-1]>b) b=hi[j-1]; }
        if (j+1<H) { if (lo[j+1]<a) a=lo[j+1]; if (hi[j+1]>b) b=hi[j+1]; }
        if (a>b) continue;
        /* Separable 1-2-1 filter. Rolling columns include diagonal neighbours
           without touching the framebuffer more than once per shadow pixel. */
        int start=a-1, prev=0, left=0, mid=0;
        for (int i=a-1;i<=b+2;i++) {
            int right=0;
            if ((unsigned)(i+1)<W) {
                right=2*mask[j][i+1]+(j?mask[j-1][i+1]:0)+(j+1<H?mask[j+1][i+1]:0);
            }
            int coverage=(left+2*mid+right+1)/2;
            left=mid;
            mid=right;
            if (coverage!=prev) {
                if (prev) fb_shade_rect(x+start-W/2,y+H/2-j,i-start,1,31-(prev*(16-abs(j-H/2)/8)+4)/8);
                start=i; prev=coverage;
            }
        }
    }
    for (int j=first;j<=last;j++)
        if (lo[j]<=hi[j]) memset(mask[j]+lo[j],0,hi[j]-lo[j]+1);
}
