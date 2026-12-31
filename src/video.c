#include "video.h"
#include "audio.h"
#include "compat.h"
#include "font.h"

#include "fmt/formats.h"
#include "fmt/fs.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __linux__
#include <dirent.h>
#endif

#include "recording.inc"

Framebuffer g_fb;
int g_screen_width = SCREEN_BASE_W;
int g_screen_height = SCREEN_BASE_H;

static SDL_Window   *s_win;
static SDL_Renderer *s_ren;
static SDL_Texture  *s_tex;
static int           s_vsync;
static int           s_565; /* D2_RGB565: textura de 16 bits (la mitad para subir a la GPU) */
static int           s_hide_cursor;  /* pantalla completa: sin puntero del mouse */
static SDL_Cursor   *s_blank_cursor; /* transparente: aunque algo lo muestre, no se ve */
static int           s_presents;
static int           s_accelerated;

#if SDL_VERSION_ATLEAST(2, 0, 18)
/* Older Linux firmware can still load the game without SDL_RenderGeometry. */
#if defined(__linux__)
#pragma weak SDL_RenderGeometry
#endif
enum { CRT_GRID = 8, CRT_SIDE = CRT_GRID + 1 };
static SDL_Vertex s_crt_vertices[CRT_SIDE * CRT_SIDE];
static int s_crt_indices[CRT_GRID * CRT_GRID * 6];
static int s_crt_curvature;

static void crt_prepare_mesh(float curve, int fill)
{
    int index = 0;
    for (int y = 0; y < CRT_SIDE; y++)
        for (int x = 0; x < CRT_SIDE; x++) {
            int i = y * CRT_SIDE + x;
            float u = (float)x / CRT_GRID, v = (float)y / CRT_GRID;
            float nx = 2.0f * u - 1.0f, ny = 2.0f * v - 1.0f;
            /* With the frame pinned, taper the warp before it reaches each
               edge. Every source pixel stays inside the display viewport. */
            float warp_x = curve * ny * ny * (fill ? 1.0f - nx * nx : 1.0f);
            float warp_y = curve * nx * nx * (fill ? 1.0f - ny * ny : 1.0f);
            s_crt_vertices[i] = (SDL_Vertex){
                { (1.0f + nx * (1.0f - warp_x)) * SCREEN_W * 0.5f,
                  (1.0f + ny * (1.0f - warp_y)) * SCREEN_H * 0.5f },
                { 255, 255, 255, 255 }, { u, v }
            };
            if (x == CRT_GRID || y == CRT_GRID)
                continue;
            s_crt_indices[index++] = i;
            s_crt_indices[index++] = i + 1;
            s_crt_indices[index++] = i + CRT_SIDE;
            s_crt_indices[index++] = i + 1;
            s_crt_indices[index++] = i + CRT_SIDE + 1;
            s_crt_indices[index++] = i + CRT_SIDE;
        }
}
#endif

/* En la tele (Batocera) no hay mouse. Con KMSDRM, SDL pone el puntero al
   crear la ventana y algunas versiones lo vuelven a mostrar con los primeros
   cuadros: se esconde y además se cambia por uno transparente. */
static void hide_cursor(void)
{
#if !(defined(__linux__) && defined(__aarch64__))
    /* PortMaster SDL drivers can crash freeing an active custom cursor at
       shutdown. On handhelds use only SDL's built-in visibility control. */
    if (!s_blank_cursor) {
        static const Uint8 none[8] = { 0 };
        s_blank_cursor = SDL_CreateCursor(none, none, 8, 8, 0, 0);
    }
    if (s_blank_cursor)
        SDL_SetCursor(s_blank_cursor);
#endif
    SDL_ShowCursor(SDL_DISABLE);
}

#ifdef D2_DESKTOP_CURSOR
static SDL_Cursor *s_gauntlet;
static int s_cursor_tried;

static SDL_Cursor *load_gauntlet(void)
{
    size_t n;
    uint32_t pal[256];
    uint8_t *data = fs_read("data/global/palette/units/pal.dat", &n);
    int ok = data && pal_load(data, n, pal) == 0;
    free(data);
    if (!ok)
        return NULL;
    Sprite sprite = {0};
    data = fs_read("data/global/ui/cursor/gaunt.dc6", &n);
    ok = data && dc6_load(data, n, &sprite) == 0;
    free(data);
    if (!ok)
        return NULL;
    SDL_Cursor *cursor = NULL;
    const SpriteFrame *f = sprite.frames;
    if (f && f->pixels && f->width > 0 && f->height > 0 && f->width <= 128 && f->height <= 128) {
        SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, f->width, f->height, 32, SDL_PIXELFORMAT_ARGB8888);
        if (surface) {
            for (int y = 0; y < f->height; y++) {
                Uint32 *row = (Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
                for (int x = 0; x < f->width; x++) {
                    int index = f->pixels[y * f->width + x];
                    /* gaunt.dc6 uses palette entry 15 for its opaque matte.
                       Keep the usual transparent DC6 skips (index 0) too. */
                    row[x] = (index == 0 || index == 15) ? 0 : (pal[index] | 0xff000000u);
                }
            }
            cursor = SDL_CreateColorCursor(surface, 0, 0);
            SDL_FreeSurface(surface);
        }
    }
    sprite_free(&sprite);
    return cursor;
}

void video_mouse_visible(int visible)
{
    if (!s_win)
        return;
    visible = visible || getenv("D2_SHOW_CURSOR");
    if (s_hide_cursor == !visible && (!visible || s_cursor_tried))
        return;
    s_hide_cursor = !visible;
    if (!visible) {
        hide_cursor();
        return;
    }
    if (!s_cursor_tried) {
        s_gauntlet = load_gauntlet();
        s_cursor_tried = 1;
    }
    SDL_SetCursor(s_gauntlet ? s_gauntlet : SDL_GetDefaultCursor());
    SDL_ShowCursor(SDL_ENABLE);
}
#endif

/* Rango visible de cada fila; una fila vacía tiene x0 > x1 */
static int16_t s_clip_x0[SCREEN_MAX_H];
static int16_t s_clip_x1[SCREEN_MAX_H];

/* Dónde dibujan las primitivas: la pantalla, o el búfer de una capa mientras
   se dibuja lo que le falta (fb_layer_update) */
static uint8_t *s_px = g_fb.px;

static int neon_check(void);

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
/* En el navegador, después de cada cuadro se espera al próximo refresco de la página (requestAnimationFrame):
   así el juego le devuelve el control al navegador (con ASYNCIFY) y va al ritmo de la pantalla */
EM_ASYNC_JS(void, web_next_frame, (void), {
    /* (como mucho 50 ms: con la página tapada el navegador da un refresco por segundo, y la carga, que dibuja la
       puerta muchas veces, se hacía eterna) */
    await new Promise(function (resolve) {
        var done = false;
        function go() { if (!done) { done = true; resolve(); } }
        requestAnimationFrame(go);
        setTimeout(go, 50);
    });
});
#define WEB_FRAME() web_next_frame()
#else
#define WEB_FRAME() ((void)0)
#endif

static int logical_width_for_display(int width, int height)
{
    if (width <= 0 || height <= 0)
        return SCREEN_BASE_W;
    int64_t logical = (int64_t)width * SCREEN_BASE_H / height;
    if (logical > SCREEN_LOGICAL_MAX_W)
        return SCREEN_LOGICAL_MAX_W;
    return logical > SCREEN_BASE_W ? (int)logical & ~7 : SCREEN_BASE_W;
}

int video_init(int headless, int fullscreen, int scale)
{
    g_screen_width = SCREEN_BASE_W;
#ifdef _WIN32
    SDL_DisplayMode dm = { 0 };
    if (!headless && SDL_GetDesktopDisplayMode(0, &dm) == 0)
        g_screen_width = logical_width_for_display(dm.w, dm.h);
    if (!headless && !fullscreen && getenv("D2_WINDOW_16_9"))
        g_screen_width = SCREEN_LOGICAL_MAX_W;
#endif
    /* Mixed-aspect LAN tests also run on non-Windows build hosts. */
    if (headless && getenv("D2_WINDOW_16_9"))
        g_screen_width = SCREEN_LOGICAL_MAX_W;
    clip_reset();
    neon_check(); /* en la Pi: probar NEON una vez (y dejarlo en el log) */
    if (headless)
        return 0;
    /* Size the initial desktop window using the same aspect as the logical view. */
    int win_w = SCREEN_W * (scale < 1 ? 1 : scale), win_h = SCREEN_H * (scale < 1 ? 1 : scale);
#ifdef _WIN32
    if (scale < 1 && dm.w > 0 && dm.h > 0) {
        int h = dm.h * 85 / 100, w = dm.w * 85 / 100;
        h = h * SCREEN_W / SCREEN_H > w ? w * SCREEN_H / SCREEN_W : h;
        if (h > SCREEN_H) {
            win_h = h;
            win_w = h * SCREEN_W / SCREEN_H;
        }
    }
#endif

    Uint32 flags = SDL_WINDOW_RESIZABLE;
    if (fullscreen)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#ifdef __EMSCRIPTEN__
    /* (en el navegador el lienzo queda en 800x600 y lo agranda la página: web/index.html) */
    flags = 0;
    win_w = SCREEN_W;
    win_h = SCREEN_H;
#endif

#ifdef D2_DESKTOP_CURSOR
    s_hide_cursor = !getenv("D2_SHOW_CURSOR");
#else
    s_hide_cursor = fullscreen && !getenv("D2_SHOW_CURSOR");
#endif
    if (s_hide_cursor)
        hide_cursor();
    s_win = SDL_CreateWindow("Sanctuary Unbound", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, win_w, win_h, flags);
    if (!s_win) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return -1;
    }
    if (s_hide_cursor)
        hide_cursor();

    /* (D2_NO_VSYNC=1: sin esperar al monitor, para medir el dibujo) */
    s_ren = SDL_CreateRenderer(s_win, -1, SDL_RENDERER_ACCELERATED | (getenv("D2_NO_VSYNC") ? 0 : SDL_RENDERER_PRESENTVSYNC));
    if (!s_ren)
        s_ren = SDL_CreateRenderer(s_win, -1, 0);
    if (!s_ren) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return -1;
    }

    SDL_RendererInfo info;
    s_accelerated = 0;
    if (SDL_GetRendererInfo(s_ren, &info) == 0) {
        s_accelerated = (info.flags & SDL_RENDERER_ACCELERATED) != 0;
        s_vsync = (info.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
        printf("render: %s%s\n", info.name, s_vsync ? " (vsync)" : "");
    }

    /* Keep the same vertical field of view and add world space on the sides.
       The darkness mask handles complete groups of eight pixels. */
    if (fullscreen) {
        int output_w = 0, output_h = 0;
        SDL_GetRendererOutputSize(s_ren, &output_w, &output_h);
        SDL_DisplayMode desktop = { 0 };
        int display = SDL_GetWindowDisplayIndex(s_win);
        if (display >= 0)
            SDL_GetDesktopDisplayMode(display, &desktop);

        /* The first drawable can still be window-sized under a compositor.
           Fullscreen desktop ultimately uses the monitor's desktop mode. */
        int width = desktop.w > 0 && desktop.h > 0 ? desktop.w : output_w;
        int height = desktop.w > 0 && desktop.h > 0 ? desktop.h : output_h;
#ifdef __ANDROID__
        /* SDL's desktop mode can still reflect portrait during startup. */
        if (output_w > output_h && output_h > 0) { width=output_w; height=output_h; }
        if (height > width) { int tmp=height; height=width; width=tmp; }
#endif
        g_screen_width = logical_width_for_display(width, height);
        clip_reset();
        fprintf(stderr, "video: desktop %dx%d, initial output %dx%d, logical %dx%d\n",
                desktop.w, desktop.h, output_w, output_h, SCREEN_W, SCREEN_H);
    }
#ifdef _WIN32
    if (!fullscreen)
        fprintf(stderr, "video: desktop %dx%d, window %dx%d, logical %dx%d\n",
                dm.w, dm.h, win_w, win_h, SCREEN_W, SCREEN_H);
#endif
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_RenderSetLogicalSize(s_ren, SCREEN_W, SCREEN_H);
    if (s_hide_cursor)
        hide_cursor();
    /* En la Pi subir el cuadro a la GPU es de lo más caro: con D2_RGB565=1 se
       sube en 16 bits (la mitad de bytes, con algo menos de precisión en los
       colores oscuros) */
    s_565 = getenv("D2_RGB565") && getenv("D2_RGB565")[0] == '1';
    s_tex = SDL_CreateTexture(s_ren, s_565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!s_tex && s_565) {
        s_565 = 0;
        s_tex = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    }
    if (s_565)
        printf("textura de 16 bits (RGB565)\n");
    if (!s_tex) {
        fprintf(stderr, "SDL_CreateTexture: %s\n", SDL_GetError());
        return -1;
    }
    video_refresh_scaling();
    return 0;
}

static int s_scaling = SCALE_DEFAULT;
#if !defined(__EMSCRIPTEN__) && !defined(D2_TOUCH) && SDL_VERSION_ATLEAST(2, 0, 12)
#define DESKTOP_COMPOSE 1
typedef struct {
    SDL_Texture *tex;
    SDL_Rect dst;
    int w, h, rgb565;
} Pane;
static Pane s_panes[4];
static int s_pane_count, s_factor, s_canvas_w, s_canvas_h;
static SDL_Texture *s_canvas;

static void free_canvas(void)
{
    if (s_canvas) SDL_DestroyTexture(s_canvas);
    s_canvas = NULL;
    for (int i = 0; i < 4; ++i) {
        if (s_panes[i].tex) SDL_DestroyTexture(s_panes[i].tex);
        s_panes[i].tex = NULL;
    }
    s_factor = s_pane_count = 0;
}

/* Integer enlargement before final filtering keeps texel interiors sharp.
   An even factor also preserves full-size quadrants in four-way split. */
static void resize_canvas(int w, int h)
{
    int factor = 0;
    if (s_scaling != SCALE_PIXEL && s_accelerated && SDL_RenderTargetSupported(s_ren)) {
        if (w >= 3 * SCREEN_W && h >= 3 * SCREEN_H) factor = 4;
        else if (2 * w >= 3 * SCREEN_W && 2 * h >= 3 * SCREEN_H) factor = 2;
    }
    if (factor != s_factor || s_canvas_w != SCREEN_W || s_canvas_h != SCREEN_H) {
        free_canvas();
        s_canvas_w = SCREEN_W;
        s_canvas_h = SCREEN_H;
        for (; factor; factor /= 2) {
            if (factor < 2) break;
            s_canvas = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                         SCREEN_W * factor, SCREEN_H * factor);
            if (s_canvas) {
                s_factor = factor;
                break;
            }
        }
    }
    if (s_canvas) SDL_SetTextureScaleMode(s_canvas, SDL_ScaleModeLinear);
}
#endif

void video_shutdown(void)
{
#ifdef D2_DESKTOP_CURSOR
    if (s_gauntlet || s_blank_cursor)
        SDL_SetCursor(SDL_GetDefaultCursor());
    if (s_gauntlet)
        SDL_FreeCursor(s_gauntlet);
    s_gauntlet = NULL;
    s_cursor_tried = 0;
#endif
    if (s_blank_cursor)
        SDL_FreeCursor(s_blank_cursor);
    s_blank_cursor = NULL;
#ifdef DESKTOP_COMPOSE
    free_canvas();
#endif
    if (s_tex) SDL_DestroyTexture(s_tex);
    if (s_ren) SDL_DestroyRenderer(s_ren);
    if (s_win) SDL_DestroyWindow(s_win);
    s_tex = NULL;
    s_ren = NULL;
    s_win = NULL;
}

int video_has_vsync(void)
{
    return s_vsync;
}

/* ---- NEON (la Pi): pasar bytes por una tabla de 256 de a 16 por vez ----
   TBL busca en tablas de hasta 64 bytes: la de 256 va en cuatro pedazos y
   cada índice cae en uno solo (fuera de rango, TBX deja lo que había). Sirve
   para byte -> byte (la luz); para convertir a colores de 32 o 16 bits son 4 o
   2 búsquedas por píxel y en el Cortex-A53 de la Pi 3 eso es más lento que
   leer la paleta de a uno. Al arrancar se compara con la versión común sobre
   datos de prueba; si no da igual, no se usa (y queda en el log). */
#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#define HAVE_NEON 1
typedef struct {
    uint8x16x4_t q[4];
} NeonLut;

static void neon_lut_load(NeonLut *t, const uint8_t *lut)
{
    for (int k = 0; k < 4; k++)
        t->q[k] = vld1q_u8_x4(lut + 64 * k);
}

static inline uint8x16_t neon_lookup(const NeonLut *t, uint8x16_t v)
{
    uint8x16_t r = vqtbl4q_u8(t->q[0], v);
    r = vqtbx4q_u8(r, t->q[1], vsubq_u8(v, vdupq_n_u8(64)));
    r = vqtbx4q_u8(r, t->q[2], vsubq_u8(v, vdupq_n_u8(128)));
    r = vqtbx4q_u8(r, t->q[3], vsubq_u8(v, vdupq_n_u8(192)));
    return r;
}
#endif
static int s_neon = -1; /* -1 sin probar, 0 no se usa, 1 se usa */

/* Un tramo del cuadro a 32 bits (ARGB8888) o a 16 (RGB565): de a 8 píxeles
   por lectura y de a 2 o 4 por escritura (los bytes en el orden de la Pi y la
   PC). Cada escritura por separado: juntas en un arreglo, GCC las arma con
   NEON en la pila y en la Pi tarda casi el doble. */
static void span_to_argb(const uint8_t *src, uint32_t *dst, int n, const uint32_t *pal)
{
    int x = 0;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    for (; x + 7 < n; x += 8) {
        uint64_t v;
        memcpy(&v, src + x, 8);
        uint64_t o0 = pal[v & 255] | (uint64_t)pal[(v >> 8) & 255] << 32;
        uint64_t o1 = pal[(v >> 16) & 255] | (uint64_t)pal[(v >> 24) & 255] << 32;
        uint64_t o2 = pal[(v >> 32) & 255] | (uint64_t)pal[(v >> 40) & 255] << 32;
        uint64_t o3 = pal[(v >> 48) & 255] | (uint64_t)pal[v >> 56] << 32;
        memcpy(dst + x, &o0, 8);
        memcpy(dst + x + 2, &o1, 8);
        memcpy(dst + x + 4, &o2, 8);
        memcpy(dst + x + 6, &o3, 8);
    }
#endif
    for (; x < n; x++)
        dst[x] = pal[src[x]];
}

static void span_to_565(const uint8_t *src, uint16_t *dst, int n, const uint16_t *pal)
{
    int x = 0;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    for (; x + 7 < n; x += 8) {
        uint64_t v;
        memcpy(&v, src + x, 8);
        uint64_t o0 = pal[v & 255] | (uint64_t)pal[(v >> 8) & 255] << 16 | (uint64_t)pal[(v >> 16) & 255] << 32 |
                      (uint64_t)pal[(v >> 24) & 255] << 48;
        uint64_t o1 = pal[(v >> 32) & 255] | (uint64_t)pal[(v >> 40) & 255] << 16 |
                      (uint64_t)pal[(v >> 48) & 255] << 32 | (uint64_t)pal[v >> 56] << 48;
        memcpy(dst + x, &o0, 8);
        memcpy(dst + x + 4, &o1, 8);
    }
#endif
    for (; x < n; x++)
        dst[x] = pal[src[x]];
}

/* Una tabla de luz sobre un tramo de la fila, de a 16 (NEON) o de a 8 por lectura */
static void darken_span(uint8_t *row, int a, int b, const uint8_t *lut, int neon);

static int neon_check(void)
{
    if (s_neon >= 0)
        return s_neon;
    s_neon = 0;
#ifdef HAVE_NEON
    uint8_t lut[256], src[256 + 37], r1[256 + 37], r2[256 + 37];
    uint32_t seed = 12345u;
    for (int i = 0; i < 256; i++) {
        seed = seed * 1664525u + 1013904223u;
        lut[i] = (uint8_t)(seed >> 24);
    }
    for (int i = 0; i < 256 + 37; i++)
        src[i] = (uint8_t)(i < 256 ? i : i * 7);
    memcpy(r1, src, sizeof r1);
    memcpy(r2, src, sizeof r2);
    darken_span(r1, 3, 256 + 33, lut, 0);
    darken_span(r2, 3, 256 + 33, lut, 1);
    s_neon = memcmp(r1, r2, sizeof r1) == 0;
    printf("NEON: %s\n", s_neon ? "enabled" : "disabled (output differs from standard renderer)");
#endif
    return s_neon;
}

/* Las paletas de la conversión: la del cuadro y la oscura (la del cuadro
   pasada por la tabla del nivel más oscuro), para aplicar la oscuridad
   pendiente al convertir. En lo iluminado cada píxel pasa por la tabla de su
   nivel (256 bytes) y después por la paleta: una paleta de 32 bits por nivel
   ocuparía los 32 KB de la caché L1 de la Pi y sería más lento. */
enum { CPAL_PLAIN, CPAL_DARK };
static uint32_t (*s_cpal32)[256];
static uint16_t (*s_cpal16)[256];
static int s_scanlines, s_curve, s_crt_fill, s_brightness = 100, s_color_filter;
static uint32_t display_color(uint32_t c, int beam);

static void convert_row(int y, void *dst, int is16);

static void convert_frame(void *dst, int pitch_px, int is16, int display);

static void convert_to_argb(uint32_t *dst, int dst_pitch_px)
{
    convert_frame(dst, dst_pitch_px, 0, 0);
}

void video_refresh_scaling(void)
{
#if SDL_VERSION_ATLEAST(2, 0, 12)
    if (!s_tex)
        return;
    int w = 0, h = 0;
    /* Preserve thin strokes when logical pixels have to share display pixels. */
    int downscale = SDL_GetRendererOutputSize(s_ren, &w, &h) == 0 &&
                    w > 0 && h > 0 && (w < SCREEN_W || h < SCREEN_H);
    int linear = downscale || s_scanlines || (s_curve && s_accelerated);
#ifdef DESKTOP_COMPOSE
    resize_canvas(w, h);
    if (s_canvas || s_scaling == SCALE_PIXEL) linear = 0;
    if (s_scaling == SCALE_SMOOTH) linear = 1;
#endif
    SDL_SetTextureScaleMode(s_tex, linear ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#endif
}

void video_set_graphics(int scanlines, int curvature, int fill, int brightness, int color_filter, int scaling)
{
    s_scaling = scaling;
    s_scanlines = scanlines;
    s_curve = curvature;
    s_crt_fill = fill;
    s_brightness = brightness;
    s_color_filter = color_filter;
    video_refresh_scaling();
#if SDL_VERSION_ATLEAST(2, 0, 18)
    s_crt_curvature = curvature && s_accelerated && SDL_RenderGeometry != NULL;
    if (s_crt_curvature)
        crt_prepare_mesh(0.00024f * curvature, fill);
#endif
}

static double s_upload_ms; /* lo que tardó la última subida del cuadro (convertir y pasarlo a la GPU) */

double video_upload_ms(void)
{
    return s_upload_ms;
}

int video_is_565(void)
{
    return s_565;
}

/* Cambia la textura a 16 bits (RGB565) o 32 (ARGB8888); en la Pi subir el
   cuadro a la GPU es de lo más caro y en 16 bits son la mitad de bytes */
void video_set_565(int on)
{
    on = on != 0;
    if (!s_ren || on == s_565)
        return;
    SDL_Texture *t = SDL_CreateTexture(s_ren, on ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!t)
        return;
    if (s_tex)
        SDL_DestroyTexture(s_tex);
    s_tex = t;
    s_565 = on;
    video_set_graphics(s_scanlines, s_curve, s_crt_fill, s_brightness, s_color_filter, s_scaling);
    printf("textura de %d bits\n", on ? 16 : 32);
}

#if SDL_VERSION_ATLEAST(2, 0, 18)
static SDL_Vertex s_text_vertices[98304];
static int s_text_count, s_text_enabled;
static SDL_Rect s_text_clip;
static float s_text_origin_x, s_text_origin_y, s_text_scale_x, s_text_scale_y;
#endif

void video_text_view(int x, int y, int width, int height, int output_width, int output_height)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    int dw, dh;
    s_text_enabled = 0;
    if (!width || !height || !s_ren || !s_accelerated || !SDL_RenderGeometry ||
        s_scaling == SCALE_PIXEL || s_crt_curvature ||
        SDL_GetRendererOutputSize(s_ren, &dw, &dh) != 0)
        return;
    float scale = fminf((float)dw / output_width, (float)dh / output_height);
    if (scale <= 1.0f)
        return;
    s_text_origin_x = (dw - output_width * scale) * 0.5f + x * scale;
    s_text_origin_y = (dh - output_height * scale) * 0.5f + y * scale;
    s_text_scale_x = width * scale / SCREEN_W;
    s_text_scale_y = height * scale / SCREEN_H;
    s_text_clip = (SDL_Rect){ (int)ceilf(s_text_origin_x), (int)ceilf(s_text_origin_y), 0, 0 };
    s_text_clip.w = (int)floorf(s_text_origin_x + width * scale) - s_text_clip.x;
    s_text_clip.h = (int)floorf(s_text_origin_y + height * scale) - s_text_clip.y;
    s_text_enabled = 1;
#else
    (void)x; (void)y; (void)width; (void)height; (void)output_width; (void)output_height;
#endif
}

int video_text_position(int *x, int *y, int *zoom, int width, int height, int align)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (s_text_enabled) {
        int factor = (int)floorf(fminf(s_text_scale_x, s_text_scale_y) + 0.12f);
        if (factor < 1)
            factor = 1;
        if (height * factor > (height + 3) * s_text_scale_y)
            return 0;
        int px = (int)lroundf(s_text_origin_x + *x * s_text_scale_x) - align * width * factor / 2;
        int py = (int)lroundf(s_text_origin_y + *y * s_text_scale_y);
        if (px < s_text_clip.x || px + width * factor > s_text_clip.x + s_text_clip.w ||
            py < s_text_clip.y || py + height * factor > s_text_clip.y + s_text_clip.h)
            return 0;
        *x = px;
        *y = py;
        *zoom = factor;
        return 1;
    }
#else
    (void)x; (void)y; (void)zoom; (void)width; (void)height; (void)align;
#endif
    return 0;
}

int video_text_mark(void)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    return s_text_count;
#else
    return 0;
#endif
}

void video_text_rollback(int mark)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    s_text_count = mark;
#else
    (void)mark;
#endif
}

int video_text_glyph(const uint8_t *pixels, int width, int height, int x, int y, int zoom,
                     const uint8_t *lut, int solid)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    for (int row = 0; row < height; row++) {
        int top = y + row * zoom;
        if (top < s_text_clip.y || top + zoom > s_text_clip.y + s_text_clip.h)
            continue;
        const uint8_t *src = pixels + row * width;
        for (int col = 0; col < width;) {
            uint8_t px = src[col];
            int first = col++;
            while (col < width && src[col] == px)
                col++;
            if (!px)
                continue;
            int left = x + first * zoom, right = x + col * zoom;
            if (left < s_text_clip.x)
                left = s_text_clip.x;
            if (right > s_text_clip.x + s_text_clip.w)
                right = s_text_clip.x + s_text_clip.w;
            if (left >= right)
                continue;
            if (s_text_count + 6 > (int)(sizeof s_text_vertices / sizeof *s_text_vertices))
                return 0;
            uint32_t rgb = g_fb.pal[solid >= 0 ? solid : lut ? lut[px] : px];
            if (s_brightness != 100 || s_color_filter)
                rgb = display_color(rgb, 0);
            SDL_Color color = { (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255 };
            SDL_Vertex a = { { (float)left, (float)top }, color, {0, 0} };
            SDL_Vertex b = { { (float)right, (float)top }, color, {0, 0} };
            SDL_Vertex c = { { (float)right, (float)(top + zoom) }, color, {0, 0} };
            SDL_Vertex d = { { (float)left, (float)(top + zoom) }, color, {0, 0} };
            SDL_Vertex quad[] = { a, b, c, a, c, d };
            memcpy(s_text_vertices + s_text_count, quad, sizeof quad);
            s_text_count += 6;
        }
    }
    return 1;
#else
    (void)pixels; (void)width; (void)height; (void)x; (void)y; (void)zoom; (void)lut; (void)solid;
    return 0;
#endif
}

static int battery_percent = -1, battery_external_power;

#ifdef __linux__
/* Some handheld kernels expose a system battery but no SDL power provider. */
static int power_field(const char *device, const char *field, char *out, size_t size)
{
    char path[384];
    snprintf(path, sizeof path, "/sys/class/power_supply/%s/%s", device, field);
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    int ok = fgets(out, (int)size, f) != NULL;
    fclose(f);
    if (ok)
        out[strcspn(out, "\r\n")] = 0;
    return ok;
}

static void read_handheld_battery(void)
{
    DIR *dir = opendir("/sys/class/power_supply");
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        const char *name = entry->d_name;
        char value[64], *end;
        if (*name == '.' || !power_field(name, "type", value, sizeof value) ||
            strcmp(value, "Battery") ||
            (power_field(name, "scope", value, sizeof value) && !strcmp(value, "Device")) ||
            (power_field(name, "present", value, sizeof value) && !strcmp(value, "0")) ||
            !power_field(name, "capacity", value, sizeof value))
            continue;
        long pct = strtol(value, &end, 10);
        if (end == value || *end || pct < 0 || pct > 100)
            continue;
        battery_percent = (int)pct;
        battery_external_power = power_field(name, "status", value, sizeof value) && !strcmp(value, "Charging");
        break;
    }
    closedir(dir);
}
#endif

enum { BATTERY_WIDTH = 80 };

static int battery_visible = 1;

void video_set_battery_visible(int visible) { battery_visible = !!visible; }
int video_battery_visible(void) { return battery_visible; }

int video_battery_width(void)
{
    if (!battery_visible)
        return 0;
    static Uint32 last;
    static int checked;
    Uint32 now = SDL_GetTicks();
#ifdef _WIN32
    const Uint32 interval = 1000;
#else
    const Uint32 interval = 15000;
#endif
    if (!checked || now - last >= interval) {
        checked = 1;
        last = now;
        int pct = -1;
        SDL_PowerState state = SDL_GetPowerInfo(NULL, &pct);
        battery_external_power = state == SDL_POWERSTATE_CHARGING;
        battery_percent = (battery_external_power || state == SDL_POWERSTATE_ON_BATTERY ||
                           state == SDL_POWERSTATE_CHARGED) && pct >= 0 && pct <= 100 ? pct : -1;
#ifdef _WIN32
        /* A laptop at its charge limit still runs on external power. */
        int online = compat_ac_online();
        if (online >= 0)
            battery_external_power = online;
#endif
#ifdef __linux__
        if (battery_percent < 0)
            read_handheld_battery();
#endif
    }
    return battery_percent < 0 ? 0 : BATTERY_WIDTH;
}

/* Once per display, after local views, screenshots and game recordings. */
void video_draw_battery(void)
{
    int w = video_battery_width();
    if (!w)
        return;
    clip_reset();
    int x = SCREEN_W - w - 4, y = 2;
    /* Composite once so the charge, digits and border share one opacity. */
    enum { BW = BATTERY_WIDTH, BH = 26 };
    uint8_t under[BH][BW];
    int left = x;
    for (int row = 0; row < BH; row++)
        memcpy(under[row], s_px + row * SCREEN_W + left, BW);
    uint8_t border = COL(R_GRAY, 14), dark = COL(R_GRAY, 0);
    uint8_t fill = !battery_external_power && battery_percent <= 15 ? COL(R_RED, 14) :
                   battery_external_power ? COL(R_STONE, 11) : COL(R_GOLD, 11);
    char label[8];
    snprintf(label, sizeof label, "%d%%", battery_percent);
    int font = font_width(label, 2) <= w - 38 ? 2 : 1;
    fb_shade_rect(x, y, w, 20, 20);
    font_draw(x + w - 36 - font_width(label, font), y + (20 - font_height(font)) / 2,
              label, font, battery_percent <= 15 && !battery_external_power ? fill : border);
    x += w - 31;
    fb_fill_rect(x, y + 3, 24, 14, border);
    fb_fill_rect(x + 24, y + 7, 3, 6, border);
    fb_fill_rect(x + 1, y + 4, 22, 12, dark);
    if (battery_percent)
        fb_fill_rect(x + 2, y + 5, (battery_percent + 4) / 5, 10, fill);
    if (battery_external_power) {
        for (int i = 0; i < 12; i++) {
            int dx = (i < 6 ? 13 : 17) - i;
            fb_fill_rect(x + dx - 1, y + 4 + i, 5, 1, dark);
            fb_fill_rect(x + dx, y + 4 + i, 3, 1, COL(R_GOLD, 15));
        }
    }
    const uint8_t *mix = g_blend[BLEND_50];
    if (mix) {
        for (int row = 0; row < BH; row++) {
            uint8_t *dst = s_px + row * SCREEN_W + left;
            for (int col = 0; col < BW; col++)
                if (dst[col] != under[row][col])
                    dst[col] = mix[dst[col] * 256 + under[row][col]];
        }
    }
}

/* Pick the largest safe logical view that divides this physical pane exactly.
   Keep the game's normal canvas for input, menus and other scaling modes. */
int video_pixel_size(int x, int y, int width, int height, int output_w, int output_h,
                     int *view_w, int *view_h)
{
#ifdef DESKTOP_COMPOSE
    int dw, dh;
    if (s_scaling != SCALE_PIXEL || !s_ren || SDL_GetRendererOutputSize(s_ren, &dw, &dh) != 0)
        return 0;
    int w = (x + width) * dw / output_w - x * dw / output_w;
    int h = (y + height) * dh / output_h - y * dh / output_h;
    /* Retain the existing 960-wide grid on 1080p and 4K. On 720p
       one split pane is only 640 pixels wide, so use its native grid. */
    if (w == 640 && (h == 360 || h == 720)) {
        *view_w = w;
        *view_h = h;
        return 1;
    }
    int max_w = (dw == 1280 && dh == 720) || (dw == 2560 && dh == 1440)
                ? SCREEN_MAX_W : SCREEN_LOGICAL_MAX_W;
    for (int k = 1; w / k >= SCREEN_BASE_W && h / k >= 540; ++k) {
        if (w % k || h % k || (w / k) % 8 || w / k > max_w || h / k > SCREEN_MAX_H)
            continue;
        *view_w = w / k;
        *view_h = h / k;
        return 1;
    }
#else
    (void)x; (void)y; (void)width; (void)height; (void)output_w; (void)output_h;
    (void)view_w; (void)view_h;
#endif
    return 0;
}

void video_capture_pane(int x, int y, int width, int height)
{
#ifdef DESKTOP_COMPOSE
    if ((!s_canvas && s_scaling != SCALE_PIXEL) || s_pane_count >= 4) return;
    Pane *p = &s_panes[s_pane_count];
    if (p->tex && (p->w != SCREEN_W || p->h != SCREEN_H || p->rgb565 != s_565)) {
        SDL_DestroyTexture(p->tex);
        p->tex = NULL;
    }
    if (!p->tex) {
        p->w = SCREEN_W;
        p->h = SCREEN_H;
        p->rgb565 = s_565;
        p->tex = SDL_CreateTexture(s_ren, s_565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_STREAMING, p->w, p->h);
    }
    void *pixels;
    int pitch;
    if (!p->tex || SDL_LockTexture(p->tex, NULL, &pixels, &pitch)) return;
    convert_frame(pixels, pitch / (s_565 ? 2 : 4), s_565, 1);
    SDL_UnlockTexture(p->tex);
    p->dst = (SDL_Rect){x, y, width, height};
    SDL_SetTextureScaleMode(p->tex, s_scaling == SCALE_SMOOTH || (width * s_factor % p->w || height * s_factor % p->h)
                                     ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    ++s_pane_count;
#else
    (void)x; (void)y; (void)width; (void)height;
#endif
}

#ifdef DESKTOP_COMPOSE
/* Keep the last presentation rectangles for SDL's logical mouse events. */
static struct { SDL_Rect logical, physical; } s_map[4];
static int s_map_count, s_dw, s_dh;

/* Bend each native-resolution pane in the coordinate system of the
   entire display. Matching mesh steps keep adjoining edges together. */
static void copy_integer(SDL_Texture *tex, const SDL_Rect *src, SDL_Rect dst)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (s_crt_curvature && dst.w > 0 && dst.h > 0) {
        SDL_Vertex vertices[CRT_SIDE * CRT_SIDE];
        float curve = 0.00024f * s_curve;
        for (int j = 0; j < CRT_SIDE; ++j) {
            for (int i = 0; i < CRT_SIDE; ++i) {
                /* A full-height pane shares its edge with two half-height
                   panes in three-player mode. Sample both at the same rows. */
                float u = (float)i / CRT_GRID, v = (float)j / CRT_GRID;
                if (!src && dst.w * 2 == s_dw) u = (float)(i / 2) / (CRT_GRID / 2);
                if (!src && dst.h * 2 == s_dh) v = (float)(j / 2) / (CRT_GRID / 2);
                float nx = 2.f * (dst.x + u * dst.w) / s_dw - 1.f;
                float ny = 2.f * (dst.y + v * dst.h) / s_dh - 1.f;
                float wx = curve * ny * ny * (s_crt_fill ? 1.f - nx*nx : 1.f);
                float wy = curve * nx * nx * (s_crt_fill ? 1.f - ny*ny : 1.f);
                if (src) {
                    u = (src->x + u * src->w) / SCREEN_W;
                    v = (src->y + v * src->h) / SCREEN_H;
                }
                vertices[j * CRT_SIDE + i] = (SDL_Vertex){
                    { (1.f + nx * (1.f - wx)) * s_dw * .5f,
                      (1.f + ny * (1.f - wy)) * s_dh * .5f },
                    {255,255,255,255}, {u,v}
                };
            }
        }
        if (!SDL_RenderGeometry(s_ren, tex, vertices, CRT_SIDE * CRT_SIDE,
                                s_crt_indices, CRT_GRID * CRT_GRID * 6)) return;
        s_crt_curvature = 0;
    }
#endif
    SDL_RenderCopy(s_ren, tex, src, &dst);
}

static void draw_integer(int count)
{
    SDL_GetRendererOutputSize(s_ren, &s_dw, &s_dh);
    if (s_dw <= 0 || s_dh <= 0) return;
    SDL_RenderSetLogicalSize(s_ren, 0, 0);
    s_map_count = count ? count : 1;
    for (int i = 0; i < s_map_count; ++i) {
        Pane *p = &s_panes[i];
        SDL_Rect r = count ? p->dst : (SDL_Rect){0, 0, SCREEN_W, SCREEN_H};
        int w = count ? p->w : SCREEN_W, h = count ? p->h : SCREEN_H;
        int x = r.x * s_dw / SCREEN_W, y = r.y * s_dh / SCREEN_H;
        int dw = (r.x + r.w) * s_dw / SCREEN_W - x;
        int dh = (r.y + r.h) * s_dh / SCREEN_H - y;
        int k = dw / w < dh / h ? dw / w : dh / h;
        int tw = w * k, th = h * k;
        /* Non-divisible windows and fixed-size menus use nearest sampling. */
        if (tw != dw || th != dh) {
            tw = dw * h <= dh * w ? dw : dh * w / h;
            th = dw * h <= dh * w ? dw * h / w : dh;
        }
        SDL_Rect dst = {x + (dw - tw) / 2, y + (dh - th) / 2, tw, th};
        s_map[i].logical = r;
        s_map[i].physical = dst;
        copy_integer(count ? p->tex : s_tex, NULL, dst);
        if (count && !r.y && r.x + r.w == SCREEN_W && battery_visible && battery_percent >= 0) {
            SDL_Rect src = {SCREEN_W - BATTERY_WIDTH - 4, 2, BATTERY_WIDTH, 26};
            int z = k ? k : 1;
            SDL_Rect b = {dst.x + tw - (BATTERY_WIDTH + 4) * z, dst.y + 2*z, BATTERY_WIDTH*z, 26*z};
            copy_integer(s_tex, &src, b);
        }
    }
    SDL_RenderSetLogicalSize(s_ren, SCREEN_W, SCREEN_H);
}

static int copy_scaled(SDL_Texture *tex, SDL_Rect r)
{
    SDL_Rect dst = {r.x * s_factor, r.y * s_factor, r.w * s_factor, r.h * s_factor};
    return SDL_RenderCopy(s_ren, tex, tex == s_tex ? &r : NULL, &dst);
}

static SDL_Texture *compose_display(int count)
{
    if (!s_canvas || (!count && s_scaling == SCALE_SMOOTH)) return s_tex;
    int area = 0;
    for (int i = 0; i < count; ++i)
        area += s_panes[i].dst.w * s_panes[i].dst.h;
    if (count && area != SCREEN_W * SCREEN_H) return s_tex;
    if (SDL_SetRenderTarget(s_ren, s_canvas)) return s_tex;
    int error = count ? 0 : SDL_RenderCopy(s_ren, s_tex, NULL, NULL);
    for (int i = 0; i < count; ++i)
        error |= copy_scaled(s_panes[i].tex, s_panes[i].dst);
    /* Only these overlays are drawn after the individual views. */
    for (int i = 0; i < count; ++i) {
        SDL_Rect r = s_panes[i].dst;
        if (r.x) error |= copy_scaled(s_tex, (SDL_Rect){r.x, r.y, 1, r.h});
        if (r.y) error |= copy_scaled(s_tex, (SDL_Rect){r.x, r.y, r.w, 1});
    }
    if (count && battery_visible && battery_percent >= 0)
        error |= copy_scaled(s_tex, (SDL_Rect){SCREEN_W - BATTERY_WIDTH - 4, 2, BATTERY_WIDTH, 26});
    SDL_SetRenderTarget(s_ren, NULL);
    return error ? s_tex : s_canvas;
}
#endif

void video_map_mouse(int *x, int *y)
{
#ifdef DESKTOP_COMPOSE
    if (!s_map_count) return;
    float scale = fminf((float)s_dw / SCREEN_W, (float)s_dh / SCREEN_H);
    int px = (int)((*x - SCREEN_W * .5f) * scale + s_dw * .5f);
    int py = (int)((*y - SCREEN_H * .5f) * scale + s_dh * .5f);
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (s_crt_curvature) {
        /* Undo the screen warp before mapping the pointer into a pane. */
        float x0 = 2.f * px / s_dw - 1.f, y0 = 2.f * py / s_dh - 1.f;
        float nx = x0, ny = y0, curve = 0.00024f * s_curve;
        for (int k = 0; k < 4; ++k) {
            nx = x0 / (1.f - curve * ny * ny * (s_crt_fill ? 1.f - nx*nx : 1.f));
            ny = y0 / (1.f - curve * nx * nx * (s_crt_fill ? 1.f - ny*ny : 1.f));
        }
        px = (int)lroundf((nx + 1.f) * .5f * s_dw);
        py = (int)lroundf((ny + 1.f) * .5f * s_dh);
    }
#endif
    for (int i = 0; i < s_map_count; ++i) {
        SDL_Rect d = s_map[i].physical, r = s_map[i].logical;
        if (px >= d.x && px < d.x+d.w && py >= d.y && py < d.y+d.h) {
            *x = r.x + (px-d.x)*r.w/d.w;
            *y = r.y + (py-d.y)*r.h/d.h;
            return;
        }
    }
    *x = *y = -1;
#else
    (void)x; (void)y;
#endif
}

void video_present(void)
{
#ifdef DESKTOP_COMPOSE
    int count = s_pane_count;
    s_pane_count = 0;
#endif
    if (!s_tex)
        return;
    void *pixels;
    int pitch;
    Uint64 t0 = SDL_GetPerformanceCounter();
    if (SDL_LockTexture(s_tex, NULL, &pixels, &pitch) != 0)
        return;
    convert_frame(pixels, pitch / (s_565 ? 2 : 4), s_565, 1);
    SDL_UnlockTexture(s_tex);
    s_upload_ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
    fb_frame_begin();
    SDL_Texture *display = s_tex;
#ifdef DESKTOP_COMPOSE
    s_map_count = 0;
    display = compose_display(count);
#endif
    SDL_RenderClear(s_ren);
#ifdef DESKTOP_COMPOSE
    if (s_scaling == SCALE_PIXEL) {
        int area = 0;
        for (int i = 0; i < count; ++i) area += s_panes[i].dst.w * s_panes[i].dst.h;
        draw_integer(area == SCREEN_W * SCREEN_H ? count : 0);
    } else {
#endif
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (s_crt_curvature &&
        SDL_RenderGeometry(s_ren, display, s_crt_vertices, CRT_SIDE * CRT_SIDE,
                           s_crt_indices, CRT_GRID * CRT_GRID * 6) < 0)
        s_crt_curvature = 0;
    if (!s_crt_curvature)
#endif
        SDL_RenderCopy(s_ren, display, NULL, NULL);
#ifdef DESKTOP_COMPOSE
    }
#endif
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (s_text_count) {
        SDL_RenderSetLogicalSize(s_ren, 0, 0);
        SDL_RenderGeometry(s_ren, NULL, s_text_vertices, s_text_count, NULL, 0);
        SDL_RenderSetLogicalSize(s_ren, SCREEN_W, SCREEN_H);
        s_text_count = 0;
    }
#endif
    SDL_RenderPresent(s_ren);
    WEB_FRAME();
    if (s_hide_cursor && s_presents < 300) { /* los primeros segundos, por las dudas */
        s_presents++;
        hide_cursor();
    }
}

/* Draw a loading frame directly at the display resolution. */
/* ---- Cinemáticas (cinema.c) ----
   El cuadro llega en YUV 4:2:0 y lo convierte la GPU (en la Pi, sin pasar
   por el procesador). Se dibuja en toda la ventana, no en los 800x600 del
   juego: en una tele ancha se ve más grande. */
static SDL_Texture *s_movie, *s_movie_hint;
static int s_hint_w, s_hint_h;

void video_movie_hint(const char *text)
{
    SDL_DestroyTexture(s_movie_hint);
    s_movie_hint = NULL;
    if (!text || !s_ren)
        return;

    int scale = 3;
    int w = font_width(text, scale) + 32, h = font_height(scale) + 18;
    if (w > SCREEN_W - 32) {
        scale = 2;
        w = font_width(text, scale) + 32;
        h = font_height(scale) + 18;
    }
    if (w > SCREEN_W || h > SCREEN_H)
        return;

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface)
        return;
    fb_fill_rect(0, 0, w, h, 0);
    font_draw(16, 9, text, scale, COL(R_GRAY, 15));
    for (int y = 0; y < h; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)surface->pixels + y * surface->pitch);
        for (int x = 0; x < w; x++)
            row[x] = g_fb.px[y * SCREEN_W + x] ? 0xfff5e6b7u : 0xff181612u;
    }
    s_movie_hint = SDL_CreateTextureFromSurface(s_ren, surface);
    SDL_FreeSurface(surface);
    s_hint_w = w;
    s_hint_h = h;
}
static int          s_movie_w, s_movie_h;
static char         s_movie_shot[256]; /* guardar el próximo cuadro ahí (depuración) */

void video_movie_shot(const char *path)
{
    snprintf(s_movie_shot, sizeof s_movie_shot, "%s", path ? path : "");
}

int video_movie_begin(int w, int h)
{
    video_record_stop();
    if (!s_ren)
        return -1;
    s_movie = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!s_movie) {
        fprintf(stderr, "cinemática: %s\n", SDL_GetError());
        return -1;
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(s_movie, SDL_ScaleModeLinear);
#endif
    s_movie_w = w;
    s_movie_h = h;
    SDL_RenderSetLogicalSize(s_ren, 0, 0);
    return 0;
}

void video_movie_frame(const uint8_t *y, int ys, const uint8_t *u, int us, const uint8_t *v, int vs)
{
    if (!s_movie)
        return;
    if (y)
        SDL_UpdateYUVTexture(s_movie, NULL, y, ys, u, us, v, vs);
    int ww, wh;
    if (SDL_GetRendererOutputSize(s_ren, &ww, &wh) != 0 || ww <= 0 || wh <= 0)
        return;
    /* Lo más grande que entra sin deformarlo */
    SDL_Rect r;
    r.w = ww;
    r.h = (int)((long long)ww * s_movie_h / s_movie_w);
    if (r.h > wh) {
        r.h = wh;
        r.w = (int)((long long)wh * s_movie_w / s_movie_h);
    }
    r.x = (ww - r.w) / 2;
    r.y = (wh - r.h) / 2;
    SDL_SetRenderDrawColor(s_ren, 0, 0, 0, 255);
    SDL_RenderClear(s_ren);
    SDL_RenderCopy(s_ren, s_movie, NULL, &r);
    if (s_movie_hint) {
        int w = s_hint_w * ww / SCREEN_W, h = s_hint_h * ww / SCREEN_W;
        SDL_Rect hint = { (ww - w) / 2, wh - h - wh / 16, w, h };
        SDL_RenderCopy(s_ren, s_movie_hint, NULL, &hint);
    }
    if (s_movie_shot[0]) { /* D2_CINEMA_SHOT: lo que se ve, como sale de la GPU */
        SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, ww, wh, 32, SDL_PIXELFORMAT_ARGB8888);
        if (sf && SDL_RenderReadPixels(s_ren, NULL, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch) == 0)
            SDL_SaveBMP(sf, s_movie_shot);
        SDL_FreeSurface(sf);
        s_movie_shot[0] = '\0';
    }
    SDL_RenderPresent(s_ren);
    WEB_FRAME();
    if (s_hide_cursor)
        hide_cursor();
}

void video_movie_end(void)
{
    video_movie_hint(NULL);
    if (s_movie)
        SDL_DestroyTexture(s_movie);
    s_movie = NULL;
    if (s_ren)
        SDL_RenderSetLogicalSize(s_ren, SCREEN_W, SCREEN_H);
}

double video_convert_bench(void)
{
    static uint32_t *buf;
    if (!buf)
        buf = malloc((size_t)SCREEN_W * SCREEN_H * sizeof *buf);
    if (!buf)
        return 0.0;
    Uint64 t0 = SDL_GetPerformanceCounter();
    convert_to_argb(buf, SCREEN_W);
    return (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/* F11 o Alt+Enter: pantalla completa (la del escritorio) o ventana; con pantalla completa no se ve el
   puntero, como al arrancar con --fullscreen */
void video_toggle_fullscreen(void)
{
#ifdef __EMSCRIPTEN__
    /* (en el navegador: la página entera, y el lienzo se agranda con ella) */
    EM_ASM({
        if (!document.fullscreenElement) document.documentElement.requestFullscreen().catch(function () {});
        else document.exitFullscreen();
    });
    return;
#endif
    if (!s_win)
        return;
    int full = (SDL_GetWindowFlags(s_win) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
    SDL_SetWindowFullscreen(s_win, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
#ifndef D2_DESKTOP_CURSOR
    s_hide_cursor = !full && !getenv("D2_SHOW_CURSOR");
#endif
    if (s_hide_cursor)
        hide_cursor();
    else
        SDL_ShowCursor(SDL_ENABLE);
}

/* El cuadro de ahora en ARGB (SCREEN_W x SCREEN_H, para grabar un video) */
void video_grab_argb(uint32_t *dst)
{
    convert_to_argb(dst, SCREEN_W);
}

int video_save_bmp(const char *path)
{
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s)
        return -1;
    convert_to_argb((uint32_t *)s->pixels, s->pitch / 4);
    int r = SDL_SaveBMP(s, path);
    SDL_FreeSurface(s);
    return r;
}

/* ---- Paletas ---- */

uint8_t  g_col[256];
uint8_t  g_ps_symbol_color[4];
uint8_t  g_light[LIGHT_LEVELS][256];
uint8_t *g_blend[BLEND_COUNT];
uint8_t  g_text_shift[TEXT_COLORS][256];
uint32_t g_text_rgb[TEXT_COLORS];

/* Dónde están las tablas dentro de pal.pl2 */
#define PL2_LIGHT       1024
#define PL2_TEXT_COLORS 439808
#define PL2_TEXT_SHIFTS 439847
#define PL2_SIZE        443175
#define PL2_HUES        341248 /* HueVariations: 111 tablas de 256 */
#define PL2_NUM_HUES    111

static uint8_t g_hue[PL2_NUM_HUES][256];
static int     g_hue_ok;

const uint8_t *fb_hue(int i)
{
    return g_hue_ok && i >= 0 && i < PL2_NUM_HUES ? g_hue[i] : NULL;
}

static const uint8_t k_ramp_base[16][3] = {
    {255, 255, 255}, /* R_GRAY  */
    {112, 160,  64}, /* R_GRASS */
    {176, 136,  88}, /* R_DIRT  */
    {168, 172, 184}, /* R_STONE */
    {200, 128,  64}, /* R_WOOD  */
    {240, 192, 152}, /* R_SKIN  */
    {232,  48,  40}, /* R_RED   */
    { 64, 104, 240}, /* R_BLUE  */
    {248, 208,  72}, /* R_GOLD  */
    {216, 200, 160}, /* R_CLOTH */
    { 48, 255,  64}, /* R_BUTTON_GREEN */
    {255,  72,  72}, /* R_BUTTON_RED */
    { 96, 155, 255}, /* R_BUTTON_BLUE */
    {255, 255,  64}, /* R_BUTTON_YELLOW */
    {200,  98, 255}, /* R_PARTY_PURPLE */
    { 67, 240, 230}, /* R_PARTY_CYAN */
};

/* Color de la rampa r, tono s: 0 = negro, 15 = color base, con una curva
   suave para que los oscuros no se empasten. */
static uint32_t ramp_color(int r, int s)
{
    float k = s == 0 ? 0.0f : powf((s + 1) / 16.0f, 0.8f);
    uint32_t cr = (uint32_t)(k_ramp_base[r][0] * k);
    uint32_t cg = (uint32_t)(k_ramp_base[r][1] * k);
    uint32_t cb = (uint32_t)(k_ramp_base[r][2] * k);
    return 0xFF000000u | (cr << 16) | (cg << 8) | cb;
}

static void match_ps_symbol_colors(void);

void pal_init_placeholder(void)
{
    for (int i = 0; i < 256; i++) {
        g_fb.pal[i] = ramp_color(i / 16, i % 16);
        g_col[i] = (uint8_t)i;
        for (int l = 0; l < LIGHT_LEVELS; l++)
            g_light[l][i] = (uint8_t)((i & 0xF0) | ((i & 15) * l / (LIGHT_LEVELS - 1)));
        for (int c = 0; c < TEXT_COLORS; c++)
            g_text_shift[c][i] = (uint8_t)i;
    }
    for (int c = 0; c < TEXT_COLORS; c++)
        g_text_rgb[c] = 0xFFFFFFFFu;
    match_ps_symbol_colors();
}

int fb_nearest_color(uint32_t argb)
{
    int r = (argb >> 16) & 0xFF, g = (argb >> 8) & 0xFF, b = argb & 0xFF;
    int best = 0, best_d = 1 << 30;
    for (int i = 0; i < 256; i++) {
        int dr = r - (int)((g_fb.pal[i] >> 16) & 0xFF);
        int dg = g - (int)((g_fb.pal[i] >> 8) & 0xFF);
        int db = b - (int)(g_fb.pal[i] & 0xFF);
        int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}


static void match_ps_symbol_colors(void)
{
    static const uint32_t colors[] = { 0xFF81AFFFu, 0xFFFF646Bu, 0xFFFF9DCFu, 0xFF64E0BCu };
    for (int i = 0; i < 4; i++)
        g_ps_symbol_color[i] = (uint8_t)fb_nearest_color(colors[i]);
}

const uint8_t *fb_firelight_palette(int intensity)
{
    static uint32_t palette[256];
    static uint8_t tables[FB_FIRELIGHT_MAX][256], ready[FB_FIRELIGHT_MAX];
    if (intensity <= 0)
        return NULL;
    if (intensity > FB_FIRELIGHT_MAX)
        intensity = FB_FIRELIGHT_MAX;
    if (memcmp(palette, g_fb.pal, sizeof palette) != 0) {
        memcpy(palette, g_fb.pal, sizeof palette);
        memset(ready, 0, sizeof ready);
    }
    uint8_t *table = tables[intensity - 1];
    if (!ready[intensity - 1]) {
        for (int i = 1; i < 256; i++) {
            uint32_t color = palette[i];
            unsigned r = ((color >> 16) & 255) + intensity * 5;
            unsigned g = ((color >> 8) & 255) + intensity * 3;
            unsigned b = (color & 255) + intensity;
            unsigned lit = ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
            table[i] = (uint8_t)fb_nearest_color(0xFF000000u | lit);
        }
        ready[intensity - 1] = 1;
    }
    return table;
}

int pal_load_menu(void)
{
    size_t n;
    uint8_t *dat = fs_read("data/global/palette/units/pal.dat", &n);
    uint32_t pal[256];
    int ok = dat && pal_load(dat, n, pal) == 0;
    if (ok) {
        memcpy(g_fb.pal, pal, sizeof pal);
        for (int i = 0; i < 256; i++)
            g_col[i] = (uint8_t)fb_nearest_color(ramp_color(i / 16, i % 16));
        match_ps_symbol_colors();
    }
    free(dat);
    return ok ? 0 : -1;
}

int pal_load_d2(const char *act)
{
    char path[128];
    size_t n, n2;
    snprintf(path, sizeof path, "data/global/palette/%s/pal.dat", act);
    uint8_t *dat = fs_read(path, &n);
    snprintf(path, sizeof path, "data/global/palette/%s/pal.pl2", act);
    uint8_t *pl2 = fs_read(path, &n2);

    uint32_t pal[256];
    int ok = dat && pl2 && pal_load(dat, n, pal) == 0 && n2 >= PL2_SIZE;
    if (ok) {
        memcpy(g_fb.pal, pal, sizeof pal);
        memcpy(g_light, pl2 + PL2_LIGHT, sizeof g_light);
        memcpy(g_text_shift, pl2 + PL2_TEXT_SHIFTS, sizeof g_text_shift);
        memcpy(g_hue, pl2 + PL2_HUES, sizeof g_hue);
        g_hue_ok = 1;
        /* Mezclas: 3 de transparencia (25, 50 y 75%), suma y multiplicación */
        static const size_t k_blend_at[BLEND_12] = { 13568, 13568 + 65536, 13568 + 131072, 210176, 275712 };
        for (int b = 0; b < BLEND_12; b++) {
            if (!g_blend[b])
                g_blend[b] = malloc(65536);
            if (g_blend[b])
                memcpy(g_blend[b], pl2 + k_blend_at[b], 65536);
        }
        /* Reduce additive spell glare without darkening transparent edges. */
        if (g_blend[BLEND_ADD] && g_blend[BLEND_75]) {
            if (!g_blend[BLEND_SPELL]) g_blend[BLEND_SPELL]=malloc(65536);
            if (g_blend[BLEND_SPELL]) for (int i=0;i<65536;i++)
                g_blend[BLEND_SPELL][i]=g_blend[BLEND_75][256*g_blend[BLEND_ADD][i]+(i&255)];
        }
        if (g_blend[BLEND_25] && g_blend[BLEND_50]) {
            if (!g_blend[BLEND_12])
                g_blend[BLEND_12] = malloc(65536);
            if (g_blend[BLEND_12])
                for (int src = 0; src < 256; src++)
                    for (int dst = 0; dst < 256; dst++) {
                        int mix = g_blend[BLEND_25][src * 256 + dst];
                        g_blend[BLEND_12][src * 256 + dst] = g_blend[BLEND_50][mix * 256 + dst];
                    }
        }
        /* Intermediate opacity steps are palette lookups, never per-pixel RGB math. */
        if (g_blend[BLEND_25] && g_blend[BLEND_50] && g_blend[BLEND_75]) {
            for (int b=BLEND_37; b<=BLEND_87; ++b) {
                if (!g_blend[b]) g_blend[b]=malloc(65536);
                if (!g_blend[b]) continue;
                for (int i=0; i<65536; ++i) {
                    int lo=g_blend[b-BLEND_37][i];
                    int hi=b==BLEND_87 ? i>>8 : g_blend[b-BLEND_37+1][i];
                    g_blend[b][i]=g_blend[BLEND_50][hi*256+lo];
                }
            }
        }
        for (int c = 0; c < TEXT_COLORS; c++) {
            const uint8_t *rgb = pl2 + PL2_TEXT_COLORS + c * 3;
            g_text_rgb[c] = 0xFF000000u | ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
        }
        for (int i = 0; i < 256; i++)
            g_col[i] = (uint8_t)fb_nearest_color(ramp_color(i / 16, i % 16));
        match_ps_symbol_colors();
    }
    free(dat);
    free(pl2);
    return ok ? 0 : -1;
}

/* ---- Recorte ---- */

/* El rectángulo que ocupa el recorte (para no recorrer lo que queda afuera) */
static int s_clip_bx0, s_clip_by0, s_clip_bx1 = SCREEN_BASE_W - 1, s_clip_by1 = SCREEN_BASE_H - 1;

static void clip_update_bounds(void)
{
    s_clip_bx0 = SCREEN_W;
    s_clip_bx1 = -1;
    s_clip_by0 = SCREEN_H;
    s_clip_by1 = -1;
    for (int y = 0; y < SCREEN_H; y++) {
        if (s_clip_x0[y] > s_clip_x1[y])
            continue;
        if (y < s_clip_by0) s_clip_by0 = y;
        s_clip_by1 = y;
        if (s_clip_x0[y] < s_clip_bx0) s_clip_bx0 = s_clip_x0[y];
        if (s_clip_x1[y] > s_clip_bx1) s_clip_bx1 = s_clip_x1[y];
    }
}

int clip_bounds(int *x0, int *y0, int *x1, int *y1)
{
    *x0 = s_clip_bx0;
    *y0 = s_clip_by0;
    *x1 = s_clip_bx1;
    *y1 = s_clip_by1;
    return s_clip_bx0 <= s_clip_bx1 && s_clip_by0 <= s_clip_by1;
}

void clip_reset(void)
{
    for (int y = 0; y < SCREEN_H; y++) {
        s_clip_x0[y] = 0;
        s_clip_x1[y] = SCREEN_W - 1;
    }
    clip_update_bounds();
}

/* Deja visible un lado de la recta que pasa por (cx, cy) con normal (nx, ny):
   side < 0 conserva donde (p - c)·n <= 0, side > 0 donde (p - c)·n >= 0. */
void clip_half_plane(float cx, float cy, float nx, float ny, int side)
{
    if (side > 0) {
        nx = -nx;
        ny = -ny;
    }
    for (int y = 0; y < SCREEN_H; y++) {
        float py = (float)y + 0.5f - cy;
        float x0 = 0.0f, x1 = (float)(SCREEN_W - 1);
        if (fabsf(nx) < 1e-6f) {
            if (py * ny > 0.0f) {
                x0 = 1.0f;
                x1 = 0.0f;
            }
        } else {
            float xb = cx - py * ny / nx - 0.5f;
            if (nx > 0.0f)
                x1 = floorf(xb);
            else
                x0 = ceilf(xb);
        }
        if (x0 < 0.0f) x0 = 0.0f;
        if (x0 > SCREEN_W) x0 = SCREEN_W;
        if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1;
        if (x1 < -1.0f) x1 = -1.0f;
        s_clip_x0[y] = (int16_t)x0;
        s_clip_x1[y] = (int16_t)x1;
    }
    clip_update_bounds();
}

static inline int clip_span(int y, int *x0, int *x1)
{
    if (y < 0 || y >= SCREEN_H)
        return 0;
    if (*x0 < s_clip_x0[y]) *x0 = s_clip_x0[y];
    if (*x1 > s_clip_x1[y]) *x1 = s_clip_x1[y];
    return *x0 <= *x1;
}

/* La oscuridad pendiente (más abajo): lo que se dibuja encima primero la
   resuelve, o solo la marca si tapa del todo esos píxeles */
static void dark_resolve_slow(int y, int a, int b);
static int s_ndark, s_dark_maxy = -1;
static inline void dark_resolve(int y, int a, int b);
static inline void dark_cover(int y, int a, int b);

static inline void put_px(int x, int y, uint8_t c)
{
    if (y >= 0 && y < SCREEN_H && x >= s_clip_x0[y] && x <= s_clip_x1[y]) {
        dark_cover(y, x, x);
        s_px[y * SCREEN_W + x] = c;
    }
}

/* ---- Primitivas ---- */

void fb_frame_begin(void);

void fb_clear(uint8_t c)
{
    fb_frame_begin(); /* todo pisado: no queda oscuridad pendiente */
    memset(g_fb.px, c, sizeof g_fb.px);
}

void fb_fill_clip(uint8_t c)
{
    for (int y = 0; y < SCREEN_H; y++)
        fb_hline(0, SCREEN_W - 1, y, c);
}

void fb_hline(int x0, int x1, int y, uint8_t c)
{
    if (x0 > x1) {
        int t = x0;
        x0 = x1;
        x1 = t;
    }
    if (!clip_span(y, &x0, &x1))
        return;
    dark_cover(y, x0, x1);
    memset(&s_px[y * SCREEN_W + x0], c, (size_t)(x1 - x0 + 1));
}

void fb_vline(int x, int y0, int y1, uint8_t c)
{
    if (y0 > y1) {
        int t = y0;
        y0 = y1;
        y1 = t;
    }
    if (y0 < 0) y0 = 0;
    if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    for (int y = y0; y <= y1; y++)
        put_px(x, y, c);
}

void fb_fill_rect(int x, int y, int w, int h, uint8_t c)
{
    for (int i = 0; i < h; i++)
        fb_hline(x, x + w - 1, y + i, c);
}

void fb_line(int x0, int y0, int x1, int y1, uint8_t c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put_px(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void fb_soft_line(int x0, int y0, int x1, int y1, uint8_t c, int mode)
{
    const uint8_t *mix=g_blend[mode];
    if (!mix) { fb_line(x0,y0,x1,y1,c); return; }
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (y0>=0 && y0<SCREEN_H && x0>=s_clip_x0[y0] && x0<=s_clip_x1[y0]) {
            dark_resolve(y0,x0,x0);
            uint8_t *dst=s_px+y0*SCREEN_W+x0;
            *dst=mix[c*256+*dst];
        }
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* Rombo isométrico centrado en (cx, cy), con media anchura hw y media altura hh. */
void fb_diamond(int cx, int cy, int hw, int hh, uint8_t fill, uint8_t edge)
{
    for (int i = 0; i < 2 * hh; i++) {
        int r = i < hh ? i : 2 * hh - 1 - i;
        int span = (r + 1) * hw / hh;
        int y = cy - hh + i;
        fb_hline(cx - span, cx + span - 1, y, fill);
        if (edge != fill) {
            put_px(cx - span, y, edge);
            put_px(cx + span - 1, y, edge);
        }
    }
}

/* Prisma isométrico: base en el rombo (cx, cy), elevado `height` píxeles. */
void fb_block(int cx, int cy, int hw, int hh, int height, uint8_t top, uint8_t left, uint8_t right)
{
    for (int x = cx - hw; x < cx; x++) {
        int yb = cy + (x - (cx - hw)) * hh / hw;
        fb_vline(x, yb - height, yb, left);
    }
    for (int x = cx; x < cx + hw; x++) {
        int yb = cy + hh - (x - cx) * hh / hw;
        fb_vline(x, yb - height, yb, right);
    }
    fb_diamond(cx, cy - height, hw, hh, top, top);
}

void fb_ellipse(int cx, int cy, int rx, int ry, uint8_t c)
{
    for (int dy = -ry; dy <= ry; dy++) {
        float t = (float)dy / (float)ry;
        int span = (int)(rx * sqrtf(1.0f - t * t) + 0.5f);
        fb_hline(cx - span, cx + span, cy + dy, c);
    }
}

/* Oscurece lo que ya está dibujado usando las tablas de luz */
void fb_shade_ellipse(int cx, int cy, int rx, int ry, int level)
{
    const uint8_t *lut = g_light[level < 0 ? 0 : level >= LIGHT_LEVELS ? LIGHT_LEVELS - 1 : level];
    for (int dy = -ry; dy <= ry; dy++) {
        int y = cy + dy;
        float t = (float)dy / (float)ry;
        int span = (int)(rx * sqrtf(1.0f - t * t) + 0.5f);
        int x0 = cx - span, x1 = cx + span;
        if (!clip_span(y, &x0, &x1))
            continue;
        dark_resolve(y, x0, x1);
        uint8_t *row = &s_px[y * SCREEN_W];
        for (int x = x0; x <= x1; x++)
            row[x] = lut[row[x]];
    }
}

void fb_shade_rect(int x, int y, int w, int h, int level)
{
    const uint8_t *lut = g_light[level < 0 ? 0 : level >= LIGHT_LEVELS ? LIGHT_LEVELS - 1 : level];
    int neon = neon_check();
    for (int j = 0; j < h; j++) {
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(y + j, &x0, &x1))
            continue;
        dark_resolve(y + j, x0, x1);
        darken_span(&s_px[(y + j) * SCREEN_W], x0, x1, lut, neon); /* de a 16 (los carteles del HUD) */
    }
}

/* Pasa un tramo de la fila por una tabla de luz: de a 16 con NEON, si no de
   a 4 píxeles por lectura (el orden de los bytes no importa: cada uno vuelve
   a su lugar) */
static void darken_span(uint8_t *row, int a, int b, const uint8_t *lut, int neon)
{
    int x = a;
#ifdef HAVE_NEON
    if (neon && b - a >= 15) { /* cargar la tabla son 16 lecturas: solo en tramos largos */
        NeonLut t;
        neon_lut_load(&t, lut);
        for (; x + 15 <= b; x += 16)
            vst1q_u8(row + x, neon_lookup(&t, vld1q_u8(row + x)));
    }
#else
    (void)neon;
#endif
    for (; x <= b && ((uintptr_t)(row + x) & 7); x++)
        row[x] = lut[row[x]];
    for (; x + 7 <= b; x += 8) {
        uint64_t v;
        memcpy(&v, row + x, 8);
        v = (uint64_t)lut[v & 255] | (uint64_t)lut[(v >> 8) & 255] << 8 | (uint64_t)lut[(v >> 16) & 255] << 16 |
            (uint64_t)lut[(v >> 24) & 255] << 24 | (uint64_t)lut[(v >> 32) & 255] << 32 |
            (uint64_t)lut[(v >> 40) & 255] << 40 | (uint64_t)lut[(v >> 48) & 255] << 48 | (uint64_t)lut[v >> 56] << 56;
        memcpy(row + x, &v, 8);
    }
    for (; x <= b; x++)
        row[x] = lut[row[x]];
}

/* ---- La oscuridad de las cuevas ----
   fb_light_mask solo anota el pedido (las luces y el recorte de ese momento).
   La oscuridad se aplica al convertir el cuadro para la GPU: cada píxel pasa
   por la tabla de luz de su nivel justo antes de la paleta, sin una pasada
   aparte por toda la pantalla. Todo lo que se dibuja después (efectos,
   carteles, el HUD) y mira lo que hay debajo primero oscurece esos píxeles;
   lo opaco solo los marca. Los marcados (en s_umask) se convierten tal cual:
   lo translúcido queda mezclado con el fondo ya oscuro, como si la oscuridad
   se hubiera aplicado antes. */
enum { DARK_LEVEL = 3, DARK_STEPS = 4096, DARK_MAXL = 16, DARK_JOBS = 4 };
typedef struct {
    int            n, same, max_y;
    int            full_d2;        /* con un solo radio: más cerca que esto (²) de una luz, luz plena */
    int            lx[DARK_MAXL], ly[DARK_MAXL], r2[DARK_MAXL];
    uint32_t       inv[DARK_MAXL]; /* (DARK_STEPS - 1) / radio² en 16.16 */
    const uint8_t *level_r;        /* con un solo radio: distancia² / 64 -> nivel */
    int16_t        x0[SCREEN_MAX_H], x1[SCREEN_MAX_H];
} DarkJob;
static DarkJob s_dark[DARK_JOBS];
static int     s_full_id;
static uint8_t s_umask[SCREEN_MAX_H][SCREEN_MAX_W / 8]; /* lo dibujado después de la oscuridad */
static int     s_umask_used;
static uint8_t s_level_of[DARK_STEPS];
static uint8_t s_level_r[DARK_JOBS][DARK_STEPS];
static int     s_level_r2[DARK_JOBS] = { -1, -1, -1, -1 };

void fb_frame_begin(void)
{
    s_ndark = 0;
    s_dark_maxy = -1;
    if (s_umask_used) {
        memset(s_umask, 0, sizeof s_umask);
        s_umask_used = 0;
    }
}

static void dark_apply_row(const DarkJob *j, int y, uint8_t *row, int neon, int xa, int xb);

void fb_light_mask(const int *in_x, const int *in_y, const int *in_r, int in_n, int max_y)
{
    if (s_ndark >= DARK_JOBS)
        return;
    if (max_y >= SCREEN_H)
        max_y = SCREEN_H - 1;
    /* Nivel de luz según la distancia (relativa al radio de cada luz): pleno
       hasta el 55% del radio, después baja hasta casi negro */
    static int built;
    if (!built) {
        for (int i = 0; i < DARK_STEPS; i++) {
            float d = sqrtf((float)i / (float)(DARK_STEPS - 1));
            int lvl = d <= 0.55f ? LIGHT_LEVELS - 1 : d >= 1.0f ? DARK_LEVEL
                    : (int)(DARK_LEVEL + (LIGHT_LEVELS - 1 - DARK_LEVEL) * (1.0f - (d - 0.55f) / 0.45f));
            s_level_of[i] = (uint8_t)lvl;
        }
        built = 1;
    }
    int q = s_ndark;
    DarkJob *j = &s_dark[q];
    /* Solo las luces que llegan a la pantalla: la de un jugador en otra zona
       (con la pantalla partida) puede estar a decenas de miles de píxeles, y
       la distancia al cuadrado no entra en un int */
    j->n = 0;
    for (int k = 0; k < in_n && j->n < DARK_MAXL; k++) {
        int r = in_r[k];
        if (r > 0 && in_x[k] > -r && in_x[k] < SCREEN_W + r && in_y[k] > -r && in_y[k] < SCREEN_H + r) {
            j->lx[j->n] = in_x[k];
            j->ly[j->n] = in_y[k];
            j->r2[j->n] = r * r;
            j->inv[j->n] = (uint32_t)(((uint64_t)(DARK_STEPS - 1) << 16) / (uint64_t)(r * r));
            j->n++;
        }
    }
    /* Lo común (solo los jugadores, todos con el mismo radio): la distancia
       al cuadrado más chica va directo a una tabla de ese radio */
    j->same = j->n > 0;
    for (int k = 1; k < j->n && j->same; k++)
        j->same = j->r2[k] == j->r2[0];
    if (j->same && j->r2[0] != s_level_r2[q] && j->r2[0] < DARK_STEPS * 64) {
        for (int i = 0; i < DARK_STEPS; i++) {
            int t = (int)((int64_t)i * 64 * (DARK_STEPS - 1) / j->r2[0]);
            s_level_r[q][i] = s_level_of[t < DARK_STEPS ? t : DARK_STEPS - 1];
        }
        s_level_r2[q] = j->r2[0];
    }
    j->full_d2 = 0;
    j->same = j->same && j->r2[0] == s_level_r2[q];
    j->level_r = s_level_r[q];
    j->max_y = max_y;
    memcpy(j->x0, s_clip_x0, sizeof j->x0);
    memcpy(j->x1, s_clip_x1, sizeof j->x1);
    /* La luz plena es la identidad (así viene en pal.pl2): esos bloques no se tocan */
    const uint8_t *full = g_light[LIGHT_LEVELS - 1];
    s_full_id = 1;
    for (int i = 0; i < 256 && s_full_id; i++)
        s_full_id = full[i] == i;
    /* Hasta dónde llega la luz plena (el nivel baja con la distancia) */
    if (j->same && s_full_id) {
        int t = 0;
        while (t < DARK_STEPS && j->level_r[t] == LIGHT_LEVELS - 1)
            t++;
        j->full_d2 = t * 64;
    }
    /* Diferida a la conversión del cuadro, o inmediata con D2_DARK_DEFER=0
       (una pasada por la pantalla; en la Pi tarda 0,5 ms más por cuadro) */
    static int defer = -1;
    if (defer < 0)
        defer = !(getenv("D2_DARK_DEFER") && getenv("D2_DARK_DEFER")[0] == '0');
    if (!defer) {
        int neon = neon_check();
        for (int y = 0; y <= max_y; y++)
            dark_apply_row(j, y, &g_fb.px[y * SCREEN_W], neon, 0, SCREEN_W - 1);
        return;
    }
    s_ndark++;
    if (max_y > s_dark_maxy)
        s_dark_maxy = max_y;
}

/* Los tramos de la fila que alcanza alguna luz, ordenados y unidos (dentro
   del recorte del pedido); dy2: la distancia vertical² a cada luz */
static int dark_intervals(const DarkJob *j, int y, int *dy2, int *ia, int *ib)
{
    int x0 = j->x0[y], x1 = j->x1[y], ni = 0;
    for (int k = 0; k < j->n; k++) {
        int dy = (y - j->ly[k]) * 2;
        dy2[k] = dy * dy;
        if (dy2[k] >= j->r2[k])
            continue;
        int half = (int)sqrtf((float)(j->r2[k] - dy2[k]));
        int a = j->lx[k] - half > x0 ? j->lx[k] - half : x0, b = j->lx[k] + half < x1 ? j->lx[k] + half : x1;
        if (a > b)
            continue;
        int i = ni++;
        while (i > 0 && ia[i - 1] > a) {
            ia[i] = ia[i - 1];
            ib[i] = ib[i - 1];
            i--;
        }
        ia[i] = a;
        ib[i] = b;
    }
    int m = 0;
    for (int i = 0; i < ni; i++) {
        if (m > 0 && ia[i] <= ib[m - 1] + 1) { /* se tocan: un solo tramo */
            if (ib[i] > ib[m - 1])
                ib[m - 1] = ib[i];
        } else {
            ia[m] = ia[i];
            ib[m] = ib[i];
            m++;
        }
    }
    return m;
}

static inline int dark_level(const DarkJob *j, int cx, const int *dy2)
{
    if (j->same) {
        int best = j->r2[0];
        for (int k = 0; k < j->n; k++) {
            int dx = cx - j->lx[k], d2 = dx * dx + dy2[k];
            if (d2 < best)
                best = d2;
        }
        int idx = best >> 6;
        return j->level_r[idx < DARK_STEPS ? idx : DARK_STEPS - 1];
    }
    uint32_t best = DARK_STEPS - 1;
    for (int k = 0; k < j->n; k++) {
        int dx = cx - j->lx[k], d2 = dx * dx + dy2[k];
        if (d2 < j->r2[k]) {
            uint32_t t = (uint32_t)(((uint64_t)(uint32_t)d2 * j->inv[k]) >> 16);
            if (t < best)
                best = t;
        }
    }
    return s_level_of[best];
}

/* Convierte las columnas a..b de la fila `src` con una de las paletas */
static inline void conv_span(const uint8_t *src, void *dst, int is16, int a, int b, int pal)
{
    if (a > b)
        return;
    if (is16)
        span_to_565(src + a, (uint16_t *)dst + a, b - a + 1, s_cpal16[pal]);
    else
        span_to_argb(src + a, (uint32_t *)dst + a, b - a + 1, s_cpal32[pal]);
}

/* Qué se hace con la oscuridad de una fila: oscurecer la fila en el lugar o
   convertirla (a 32 o 16 bits) con la paleta de cada nivel de luz */
typedef enum { DW_DARKEN, DW_ARGB, DW_565 } DarkOut;

#if defined(__GNUC__)
#define DW_INLINE static inline __attribute__((always_inline))
#else
#define DW_INLINE static inline
#endif

/* Los tramos de la fila con luz plena seguro (ordenados y unidos): donde la
   distancia² a alguna luz es menor que full_d2. dy2: como en dark_intervals. */
static int dark_cores(const DarkJob *j, const int *dy2, int *ca, int *cb)
{
    int nc = 0;
    for (int k = 0; k < j->n; k++) {
        int m = j->full_d2 - dy2[k]; /* dx² < m */
        if (m <= 0)
            continue;
        int h = (int)sqrtf((float)m);
        while (h > 0 && h * h >= m)
            h--;
        while ((h + 1) * (h + 1) < m)
            h++;
        int a = j->lx[k] - h, b = j->lx[k] + h, i = nc++;
        while (i > 0 && ca[i - 1] > a) {
            ca[i] = ca[i - 1];
            cb[i] = cb[i - 1];
            i--;
        }
        ca[i] = a;
        cb[i] = b;
    }
    int n = 0;
    for (int i = 0; i < nc; i++) {
        if (n > 0 && ca[i] <= cb[n - 1] + 1) {
            if (cb[i] > cb[n - 1])
                cb[n - 1] = cb[i];
        } else {
            ca[n] = ca[i];
            cb[n] = cb[i];
            n++;
        }
    }
    return n;
}

/* Un tramo con luz plena (que es la identidad): oscurecer no lo cambia */
DW_INLINE void dark_full(DarkOut out, const uint8_t *src, void *dst, int a, int b)
{
    if (out != DW_DARKEN)
        conv_span(src, dst, out == DW_565, a, b, CPAL_PLAIN);
}

/* Un bloque alcanzado por la luz (a..b, hasta 4 píxeles) con su nivel */
DW_INLINE void dark_block(DarkOut out, uint8_t *row, const uint8_t *src, void *dst, int a, int b, int lvl)
{
    if (out == DW_DARKEN) {
        if (lvl == LIGHT_LEVELS - 1 && s_full_id) /* la luz plena suele ser la identidad */
            return;
        const uint8_t *lut = g_light[lvl];
        if (b - a == 3) {
            uint32_t v;
            memcpy(&v, row + a, 4);
            v = (uint32_t)lut[v & 255] | (uint32_t)lut[(v >> 8) & 255] << 8 | (uint32_t)lut[(v >> 16) & 255] << 16 |
                (uint32_t)lut[v >> 24] << 24;
            memcpy(row + a, &v, 4);
        } else {
            for (int x = a; x <= b; x++)
                row[x] = lut[row[x]];
        }
        return;
    }
    /* Convertir: los 4 píxeles de una lectura y las búsquedas intercaladas
       (de a uno, cada píxel encadena tres lecturas y el procesador de la Pi,
       que ejecuta en orden, las espera una por una) */
    const uint8_t *lut = g_light[lvl];
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    if (b - a == 3) {
        uint32_t v;
        memcpy(&v, src + a, 4);
        unsigned c0 = lut[v & 255], c1 = lut[(v >> 8) & 255], c2 = lut[(v >> 16) & 255], c3 = lut[v >> 24];
        if (out == DW_ARGB) {
            const uint32_t *p = s_cpal32[CPAL_PLAIN];
            uint64_t o0 = p[c0] | (uint64_t)p[c1] << 32, o1 = p[c2] | (uint64_t)p[c3] << 32;
            memcpy((uint32_t *)dst + a, &o0, 8);
            memcpy((uint32_t *)dst + a + 2, &o1, 8);
        } else {
            const uint16_t *p = s_cpal16[CPAL_PLAIN];
            uint64_t o = p[c0] | (uint64_t)p[c1] << 16 | (uint64_t)p[c2] << 32 | (uint64_t)p[c3] << 48;
            memcpy((uint16_t *)dst + a, &o, sizeof o);
        }
        return;
    }
#endif
    if (out == DW_ARGB) {
        const uint32_t *p = s_cpal32[CPAL_PLAIN];
        for (int x = a; x <= b; x++)
            ((uint32_t *)dst)[x] = p[lut[src[x]]];
    } else {
        const uint16_t *p = s_cpal16[CPAL_PLAIN];
        for (int x = a; x <= b; x++)
            ((uint16_t *)dst)[x] = p[lut[src[x]]];
    }
}

/* Un tramo que ninguna luz alcanza: todo oscuro */
DW_INLINE void dark_gap(DarkOut out, uint8_t *row, int neon, const uint8_t *src, void *dst, int a, int b)
{
    if (out == DW_DARKEN)
        darken_span(row, a, b, g_light[DARK_LEVEL], neon);
    else
        conv_span(src, dst, out == DW_565, a, b, CPAL_DARK);
}

/* La oscuridad de un pedido en la fila y, solo en las columnas xa..xb. Lo que
   ninguna luz alcanza va oscuro de una; en lo alcanzado, el nivel se calcula
   una vez cada 4 píxeles (bloques alineados de a 4 desde el comienzo del
   tramo, en su centro): cambia de a un nivel cada 4 o 5 píxeles, no se nota.
   `row` es la fila a oscurecer (DW_DARKEN); src y dst, la fila a convertir. */
DW_INLINE void dark_walk(const DarkJob *j, int y, int xa, int xb, DarkOut out, uint8_t *row, int neon,
                         const uint8_t *src, void *dst)
{
    if (y > j->max_y || j->x0[y] > j->x1[y])
        return;
    int x0 = j->x0[y] > xa ? j->x0[y] : xa, x1 = j->x1[y] < xb ? j->x1[y] : xb;
    if (x0 > x1)
        return;
    int dy2[DARK_MAXL], ia[DARK_MAXL], ib[DARK_MAXL], ca[DARK_MAXL], cb[DARK_MAXL];
    int ni = dark_intervals(j, y, dy2, ia, ib);
    int nc = j->full_d2 ? dark_cores(j, dy2, ca, cb) : 0, ci = 0;
    int x = x0;
    for (int i = 0; i < ni && x <= x1; i++) {
        int a = ia[i], b = ib[i];
        if (b < x)
            continue;
        if (a > x)
            dark_gap(out, row, neon, src, dst, x, a - 1 < x1 ? a - 1 : x1);
        for (int bx = a; bx <= b && bx <= x1;) {
            int last = (bx | 3) <= b ? (bx | 3) : b;
            /* Bloques enteros dentro de un núcleo de luz plena: de corrido, sin
               calcular el nivel de cada uno (su centro está en el núcleo) */
            while (ci < nc && cb[ci] < last)
                ci++;
            if (ci < nc && ca[ci] <= bx) {
                int e = cb[ci] >= b ? b : ((cb[ci] + 1) & ~3) - 1; /* fin del último bloque entero adentro */
                int p0 = bx > x0 ? bx : x0, p1 = e < x1 ? e : x1;
                if (p0 <= p1)
                    dark_full(out, src, dst, p0, p1);
                bx = e + 1;
                continue;
            }
            if (last >= x0)
                dark_block(out, row, src, dst, bx > x0 ? bx : x0, last < x1 ? last : x1,
                           dark_level(j, (bx + last) / 2, dy2));
            bx = last + 1;
        }
        x = b + 1;
    }
    if (x <= x1)
        dark_gap(out, row, neon, src, dst, x, x1);
}

/* La oscuridad de un pedido sobre la fila `row` (la fila y de la pantalla o
   una copia), solo en las columnas xa..xb */
static void dark_apply_row(const DarkJob *j, int y, uint8_t *row, int neon, int xa, int xb)
{
    dark_walk(j, y, xa, xb, DW_DARKEN, row, neon, NULL, NULL);
}

/* Marca como ya resueltos los píxeles a..b de la fila y (en línea: las letras, las líneas y los tramos la llaman
   miles de veces por cuadro) */
DW_INLINE void umark(int y, int a, int b)
{
    uint8_t *m = s_umask[y];
    int ba = a >> 3, bb = b >> 3;
    if (ba == bb) {
        m[ba] |= (uint8_t)((0xFF << (a & 7)) & (0xFF >> (7 - (b & 7))));
    } else {
        m[ba] |= (uint8_t)(0xFF << (a & 7));
        if (bb - ba > 1)
            memset(m + ba + 1, 0xFF, (size_t)(bb - ba - 1));
        m[bb] |= (uint8_t)(0xFF >> (7 - (b & 7)));
    }
    s_umask_used = 1;
}

/* Antes de dibujar encima de la oscuridad: los píxeles a..b de la fila y que
   todavía no la tienen la reciben ya (en la pantalla) y quedan marcados. Solo
   dentro de los pedidos: el mundo de la otra mitad de la pantalla partida se
   dibuja después del pedido de la primera y no tiene que quedar marcado. */
static void dark_resolve_slow(int y, int a, int b)
{
    if (a < 0)
        a = 0;
    if (b > SCREEN_W - 1)
        b = SCREEN_W - 1;
    if (a > b)
        return;
    uint8_t *row = &g_fb.px[y * SCREEN_W];
    const uint8_t *m = s_umask[y];
    int done = 1;
    for (int x = a; x <= b && done; x++)
        done = (m[x >> 3] >> (x & 7)) & 1;
    if (done)
        return;
    uint8_t tmp[SCREEN_W];
    for (int q = 0; q < s_ndark; q++) {
        const DarkJob *j = &s_dark[q];
        if (y > j->max_y)
            continue;
        int c0 = j->x0[y] > a ? j->x0[y] : a, c1 = j->x1[y] < b ? j->x1[y] : b;
        if (c0 > c1)
            continue;
        /* Lo común: nada del tramo estaba marcado: directo en la fila (sin la copia ni mirar cada píxel) */
        int ba = c0 >> 3, bb = c1 >> 3, any = 0;
        if (ba == bb)
            any = m[ba] & (uint8_t)((0xFF << (c0 & 7)) & (0xFF >> (7 - (c1 & 7))));
        else {
            any = (m[ba] & (uint8_t)(0xFF << (c0 & 7))) | (m[bb] & (uint8_t)(0xFF >> (7 - (c1 & 7))));
            for (int k = ba + 1; k < bb && !any; k++)
                any = m[k];
        }
        if (!any) {
            dark_apply_row(j, y, row, 0, c0, c1);
            umark(y, c0, c1);
            continue;
        }
        memcpy(tmp + c0, row + c0, (size_t)(c1 - c0 + 1));
        dark_apply_row(j, y, tmp, 0, c0, c1);
        for (int x = c0; x <= c1; x++)
            if (!((m[x >> 3] >> (x & 7)) & 1))
                row[x] = tmp[x];
        umark(y, c0, c1);
    }
}

static inline void dark_resolve(int y, int a, int b)
{
    if (s_ndark && y >= 0 && y <= s_dark_maxy && a <= b)
        dark_resolve_slow(y, a, b);
}

typedef struct {
    int from, to, weight;
} ViewSample;

static ViewSample view_sample(int pixel, int dst_size, int src_size)
{
    /* Sample the destination pixel's center on a four-step subpixel grid. */
    int position = ((2 * pixel + 1) * src_size * 2 + dst_size / 2) / dst_size - 2;
    if (position < 0)
        position = 0;
    int from = position / 4;
    return (ViewSample){ from, from + (from + 1 < src_size), position % 4 };
}

static uint8_t view_blend(uint8_t a, uint8_t b, int weight)
{
    if (!weight || a == b)
        return a;
    if (weight == 2)
        return g_blend[BLEND_50][a * 256 + b];
    return g_blend[BLEND_25][weight == 1 ? b * 256 + a : a * 256 + b];
}

/* Filter reduced panes before copying them into the shared output. */
static void fb_copy_reduced_view(uint8_t *dst, int pitch, int x, int w, int h)
{
    ViewSample columns[SCREEN_MAX_W];
    for (int c = 0; c < w; c++)
        columns[c] = view_sample(c, w, SCREEN_W);
    for (int row = 0; row < h; row++) {
        ViewSample sample = view_sample(row, h, SCREEN_H);
        dark_resolve(sample.from, 0, SCREEN_W - 1);
        if (sample.weight)
            dark_resolve(sample.to, 0, SCREEN_W - 1);
        const uint8_t *top = g_fb.px + sample.from * SCREEN_W;
        const uint8_t *bottom = g_fb.px + sample.to * SCREEN_W;
        uint8_t *out = dst + row * pitch + x;
        for (int c = 0; c < w; c++) {
            ViewSample col = columns[c];
            uint8_t a = view_blend(top[col.from], top[col.to], col.weight);
            out[c] = sample.weight ? view_blend(a, view_blend(bottom[col.from], bottom[col.to], col.weight),
                                                sample.weight) : a;
        }
    }
}

/* Resolve darkness before copying a local view into the shared output. */
void fb_copy_view(uint8_t *dst, int pitch, int x, int w, int h)
{
    if (h <= SCREEN_H && w <= SCREEN_W && (h < SCREEN_H || w < SCREEN_W) &&
        g_blend[BLEND_25] && g_blend[BLEND_50]) {
        fb_copy_reduced_view(dst, pitch, x, w, h);
        return;
    }
    int cols[SCREEN_MAX_W];
    for (int c = 0; c < w; c++)
        cols[c] = c * SCREEN_W / w;
    for (int row = 0; row < h; row++) {
        int src_y = row * SCREEN_H / h;
        dark_resolve(src_y, 0, SCREEN_W - 1);
        const uint8_t *src = g_fb.px + src_y * SCREEN_W;
        uint8_t *out = dst + row * pitch + x;
        for (int c = 0; c < w; c++)
            out[c] = src[cols[c]];
    }
}

/* Use the split viewport's HUD scale over the existing shared world view. */
/* Indexed PNG with uncompressed DEFLATE blocks. No new runtime dependency
   on handhelds. Each scanline is one block, so memory stays bounded. */
static void card_u32(uint8_t *p, uint32_t v)
{
    p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v;
}

static int card_chunk(FILE *f,const char *type,const uint8_t *data,unsigned len)
{
    uint8_t header[8],tail[4];
    card_u32(header,len);
    memcpy(header+4,type,4);
    uint32_t crc=0xffffffffu;
    for (unsigned i=0;i<len+4;i++) {
        crc^=i<4?header[4+i]:data[i-4];
        for (int j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    card_u32(tail,~crc);
    return fwrite(header,1,8,f)==8 && (!len || fwrite(data,1,len,f)==len) && fwrite(tail,1,4,f)==4;
}

static int card_png(SDL_Surface *card,const char *path)
{
    if (!card || card->w<1 || card->w>MEM_W || card->h<1 || card->h>4096 ||
        card->format->BytesPerPixel!=1 || !card->format->palette || card->format->palette->ncolors!=256) return -1;
    FILE *f=fopen(path,"wb");
    if (!f) return -1;
    uint8_t header[13]={0}, colors[768], row[MEM_W+12];
    card_u32(header,card->w); card_u32(header+4,card->h);
    header[8]=8; header[9]=3;
    for (int i=0;i<256;i++) {
        SDL_Color c=card->format->palette->colors[i];
        colors[i*3]=c.r; colors[i*3+1]=c.g; colors[i*3+2]=c.b;
    }
    int ok=fwrite("\211PNG\r\n\032\n",1,8,f)==8 && card_chunk(f,"IHDR",header,13) && card_chunk(f,"PLTE",colors,768);
    uint32_t a=1,b=0;
    for (int y=0;y<card->h && ok;y++) {
        uint8_t *out=row;
        if (!y) { *out++=0x78; *out++=1; }
        unsigned n=card->w+1;
        *out++=y==card->h-1;
        *out++=n; *out++=n>>8; *out++=~n; *out++=(~n)>>8;
        *out=0;
        memcpy(out+1,(uint8_t *)card->pixels+y*card->pitch,card->w);
        for (unsigned k=0;k<n;k++) { a=(a+out[k])%65521; b=(b+a)%65521; }
        out+=n;
        if (y==card->h-1) { card_u32(out,(b<<16)|a); out+=4; }
        ok=card_chunk(f,"IDAT",row,out-row);
    }
    ok=ok && card_chunk(f,"IEND",NULL,0);
    if (fclose(f) || !ok) { remove(path); return -1; }
    return 0;
}

int video_export_memorial(const char *bmp,const char *path)
{
    SDL_Surface *card=SDL_LoadBMP(bmp);
    int result=card_png(card,path);
    SDL_FreeSurface(card);
    return result;
}

/* Build a keepsake from the unfiltered scene, without resizing the live window. */
int video_memorial(const char *path, int H, int (*portrait)(void *,uint8_t *), void (*draw)(void *, int, int), void *context)
{
    enum { W = MEM_W };
    if (H < MEM_LIST_Y || H > 4096) return -1;
    SDL_Surface *card = SDL_CreateRGBSurfaceWithFormat(0, W, H, 8, SDL_PIXELFORMAT_INDEX8);
    if (!card || card->pitch != W) {
        SDL_FreeSurface(card);
        return -1;
    }
    SDL_Color palette[256];
    for (int i = 0; i < 256; i++) {
        uint32_t rgb = g_fb.pal[i];
        palette[i] = (SDL_Color){rgb >> 16, rgb >> 8, rgb, 255};
    }
    SDL_SetPaletteColors(card->format->palette, palette, 0, 256);
    int w = SCREEN_W, h = SCREEN_H, sw = MEM_PHOTO_W, sh = sw * h / w;
    if (sh > MEM_PHOTO_H) {
        sh = MEM_PHOTO_H;
        sw = sh * w / h;
    }
    uint8_t *pixels = card->pixels, *screen = s_px;
    memset(pixels, 0, W * H);
    for (int y = 0; !portrait && y < sh; y++) {
        int row = y * h / sh;
        dark_resolve(row, 0, w - 1);
        for (int x = 0; x < sw; x++)
            pixels[(MEM_PHOTO_Y + (MEM_PHOTO_H - sh) / 2 + y) * W + MEM_PHOTO_X + (MEM_PHOTO_W - sw) / 2 + x] = screen[row * w + x * w / sw];
    }
    int ndark = s_ndark;
    s_ndark = 0;
    /* Keep the fixed clip arrays within bounds even for long kill lists. */
    int old_text = s_text_enabled;
    s_text_enabled = 0;
    g_screen_width = W;
    int ready=1;
    for (int top=0; top<H; top+=MEM_BAND) {
        s_px = pixels + top*W;
        g_screen_height = H-top > MEM_BAND ? MEM_BAND : H-top;
        clip_reset();
        if (!top && portrait && !portrait(context,pixels)) { ready=0; break; }
        draw(context,top,H);
    }
    s_text_enabled = old_text;
    s_px = screen;
    s_ndark = ndark;
    g_screen_width = w;
    g_screen_height = h;
    clip_reset();
    int result = !ready ? -1 : portrait ? card_png(card,path) : SDL_SaveBMP(card, path);
    SDL_FreeSurface(card);
    return result;
}

void fb_draw_hud_view(int x, int width, int source_w, void (*draw)(void *), void *context)
{
    enum { SOURCE_H = 280 };
    static uint8_t before[SCREEN_LOGICAL_MAX_W * SOURCE_H];
    static uint8_t hud[SCREEN_LOGICAL_MAX_W * SOURCE_H];
    const int screen_w = SCREEN_W, screen_h = SCREEN_H;
    /* Scale by width even on tall panes, without a virtual height cap. */
    int height = (SOURCE_H * width + source_w / 2) / source_w;
    if (height > screen_h) height = screen_h;
    int top = screen_h - height;
    uint8_t *screen = s_px;
    for (int y = top; y < screen_h; y++)
        dark_resolve(y, x, x + width - 1);
    for (int y = 0; y < SOURCE_H; y++) {
        int sample_y = (y * height + SOURCE_H - 1) / SOURCE_H;
        const uint8_t *row = screen + (top + (sample_y < height ? sample_y : height - 1)) * screen_w + x;
        for (int col = 0; col < source_w; col++) {
            int sample_x = (col * width + source_w - 1) / source_w;
            before[y * source_w + col] = row[sample_x < width ? sample_x : width - 1];
        }
    }
    memcpy(hud, before, (size_t)source_w * SOURCE_H);
    int ndark = s_ndark;
    s_ndark = 0;
    s_px = hud;
    g_screen_width = source_w;
    g_screen_height = SOURCE_H;
    clip_reset();
#if SDL_VERSION_ATLEAST(2, 0, 18)
    /* Direct text bypasses the HUD bitmap. Apply its offset and scale too. */
    float ox = s_text_origin_x, oy = s_text_origin_y;
    float sx = s_text_scale_x, sy = s_text_scale_y;
    s_text_origin_x += x * sx;
    s_text_origin_y += top * sy;
    s_text_scale_x = sx * width / source_w;
    s_text_scale_y = sy * height / SOURCE_H;
#endif
    draw(context);
#if SDL_VERSION_ATLEAST(2, 0, 18)
    s_text_origin_x = ox;
    s_text_origin_y = oy;
    s_text_scale_x = sx;
    s_text_scale_y = sy;
#endif
    s_px = screen;
    s_ndark = ndark;
    g_screen_width = screen_w;
    g_screen_height = screen_h;
    clip_reset();
    for (int y = 0; y < height; y++) {
        int src_y = y * SOURCE_H / height;
        uint8_t *row = screen + (top + y) * screen_w + x;
        for (int col = 0; col < width; col++) {
            int i = src_y * source_w + col * source_w / width;
            if (hud[i] != before[i])
                row[col] = hud[i];
        }
    }
}

/* Lo opaco (que pisa los píxeles a..b sin mirar lo que había) no necesita la
   oscuridad debajo: solo se marca para que la conversión lo deje como está */
static void dark_cover_slow(int y, int a, int b)
{
    for (int q = 0; q < s_ndark; q++) {
        const DarkJob *j = &s_dark[q];
        if (y > j->max_y)
            continue;
        int c0 = j->x0[y] > a ? j->x0[y] : a, c1 = j->x1[y] < b ? j->x1[y] : b;
        if (c0 <= c1)
            umark(y, c0, c1);
    }
}

static inline void dark_cover(int y, int a, int b)
{
    if (s_ndark && y >= 0 && y <= s_dark_maxy && a <= b)
        dark_cover_slow(y, a, b);
}

/* La fila y del cuadro convertida, con la oscuridad pendiente: cada tramo
   de un pedido con la paleta de su nivel de luz; lo dibujado después de la
   oscuridad (marcado en s_umask) con la del cuadro */
#ifndef __EMSCRIPTEN__
static int recording_needs_conversion(void) { return s_ndark!=0; }
#endif

static void convert_row(int y, void *dst, int is16)
{
    const uint8_t *src = g_fb.px + y * SCREEN_W;
    const DarkJob *jq[DARK_JOBS];
    int nq = 0;
    if (y <= s_dark_maxy)
        for (int q = 0; q < s_ndark; q++) {
            const DarkJob *j = &s_dark[q];
            if (y > j->max_y || j->x0[y] > j->x1[y])
                continue;
            int i = nq++; /* ordenados por dónde empiezan */
            while (i > 0 && jq[i - 1]->x0[y] > j->x0[y]) {
                jq[i] = jq[i - 1];
                i--;
            }
            jq[i] = j;
        }
    if (!nq) {
        conv_span(src, dst, is16, 0, SCREEN_W - 1, CPAL_PLAIN);
        return;
    }
    int apart = 0;
    for (int i = 1; i < nq; i++)
        apart |= jq[i]->x0[y] <= jq[i - 1]->x1[y];
    if (apart) { /* pedidos que se pisan (no debería pasar): la fila oscurecida aparte */
        uint8_t tmp[SCREEN_W];
        memcpy(tmp, src, SCREEN_W);
        for (int i = 0; i < nq; i++)
            dark_apply_row(jq[i], y, tmp, neon_check(), 0, SCREEN_W - 1);
        conv_span(tmp, dst, is16, 0, SCREEN_W - 1, CPAL_PLAIN);
    } else {
        int x = 0;
        for (int i = 0; i < nq; i++) {
            conv_span(src, dst, is16, x, jq[i]->x0[y] - 1, CPAL_PLAIN);
            if (is16)
                dark_walk(jq[i], y, 0, SCREEN_W - 1, DW_565, NULL, 0, src, dst);
            else
                dark_walk(jq[i], y, 0, SCREEN_W - 1, DW_ARGB, NULL, 0, src, dst);
            x = jq[i]->x1[y] + 1;
        }
        conv_span(src, dst, is16, x, SCREEN_W - 1, CPAL_PLAIN);
    }
    if (s_umask_used) { /* lo dibujado después de la oscuridad queda como está */
        const uint8_t *m = s_umask[y];
        for (int k = 0; k < SCREEN_W / 8; k++) {
            if (!(k & 7) && k + 8 <= SCREEN_W / 8) { /* de a 8 bytes de la máscara: casi todo vacío */
                uint64_t w;
                memcpy(&w, m + k, 8);
                if (!w) {
                    k += 7;
                    continue;
                }
            }
            if (!m[k])
                continue;
            if (m[k] == 0xFF) {
                int e = k;
                while (e + 1 < SCREEN_W / 8 && m[e + 1] == 0xFF)
                    e++;
                conv_span(src, dst, is16, k * 8, e * 8 + 7, CPAL_PLAIN);
                k = e;
                continue;
            }
            for (int bit = 0; bit < 8; bit++)
                if ((m[k] >> bit) & 1)
                    conv_span(src, dst, is16, k * 8 + bit, k * 8 + bit, CPAL_PLAIN);
        }
    }
}

static unsigned display_channel(int channel, int beam)
{
    /* Keep the display usable at the bottom of the brightness slider. */
    int gain = s_brightness < 100 ? 25 + s_brightness * 75 / 100 : s_brightness;
    channel = channel * gain / 100;
    if (beam)
        channel += ((channel + 3) / 7) * s_scanlines / 100;
    return (unsigned)(channel < 0 ? 0 : channel > 255 ? 255 : channel);
}

static uint32_t display_color(uint32_t c, int beam)
{
    int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    if (s_color_filter == 1) {
        int contrast = (r - g) / 2;
        b += contrast;
    } else if (s_color_filter == 2) {
        int contrast = (b - (r + g) / 2) / 2;
        r += contrast;
    }
    return (c & 0xFF000000u) | (display_channel(r, beam) << 16) |
           (display_channel(g, beam) << 8) | display_channel(b, beam);
}

static void convert_frame(void *dst, int pitch_px, int is16, int display)
{
    static uint32_t pal32[2][2][256];
    static uint16_t pal16[2][2][256];
    int crt = display && s_scanlines > 0;
    for (int bank = 0; bank <= crt; bank++) {
        s_cpal32 = pal32[bank];
        s_cpal16 = pal16[bank];
        for (int i = 0; i < 256; i++) {
            uint32_t c = g_fb.pal[i];
            /* The gap rows keep their original luminance. Lift only the beam rows. */
            if (display && (bank || s_brightness != 100 || s_color_filter))
                c = display_color(c, bank);
            if (is16)
                s_cpal16[CPAL_PLAIN][i] = (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
            else
                s_cpal32[CPAL_PLAIN][i] = c;
        }
        if (s_ndark)
            for (int i = 0; i < 256; i++) {
                if (is16)
                    s_cpal16[CPAL_DARK][i] = s_cpal16[CPAL_PLAIN][g_light[DARK_LEVEL][i]];
                else
                    s_cpal32[CPAL_DARK][i] = s_cpal32[CPAL_PLAIN][g_light[DARK_LEVEL][i]];
            }
    }
    for (int y = 0; y < SCREEN_H; y++) {
        s_cpal32 = pal32[y & crt];
        s_cpal16 = pal16[y & crt];
        convert_row(y, is16 ? (void *)((uint16_t *)dst + (size_t)y * pitch_px) : (void *)((uint32_t *)dst + (size_t)y * pitch_px),
                    is16);
    }
}

void fb_blit_shade(const uint8_t *px, int w, int h, int x, int y, int level)
{
    const uint8_t *lut = g_light[level < 0 ? 0 : level >= LIGHT_LEVELS ? LIGHT_LEVELS - 1 : level];
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        const uint8_t *src = px + j * w + (x0 - x);
        uint8_t *dst = &s_px[sy * SCREEN_W + x0];
        for (int i = 0; i <= x1 - x0; i++)
            if (src[i])
                dst[i] = lut[dst[i]];
    }
}

/* Las sombras de los tiles por tramos: cada tramo pasa por la tabla de luz
   como la oscuridad (de a 16 con NEON) */
void fb_blit_shade_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, int level)
{
    if (!spans) {
        fb_blit_shade(px, w, h, x, y, level);
        return;
    }
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint8_t *lut = g_light[level < 0 ? 0 : level >= LIGHT_LEVELS ? LIGHT_LEVELS - 1 : level];
    int neon = neon_check();
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int sy = y + j, cx0 = s_clip_x0[sy], cx1 = s_clip_x1[sy];
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[j]), *end = (const uint16_t *)(spans + ofs[j + 1]);
        uint8_t *row = &s_px[sy * SCREEN_W];
        for (; r < end; r += 2) {
            int a = x + r[0], b = a + r[1] - 1;
            if (a < cx0) a = cx0;
            if (b > cx1) b = cx1;
            if (a <= b) {
                dark_resolve(sy, a, b);
                darken_span(row, a, b, lut, neon);
            }
        }
    }
}

void fb_blit_remap(const uint8_t *px, int w, int h, int x, int y, const uint8_t lut[256])
{
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        const uint8_t *src = px + j * w + (x0 - x);
        uint8_t *dst = &s_px[sy * SCREEN_W + x0];
        int run = -1; /* (como fb_blit_scaled: se marca lo pintado) */
        for (int i = 0; i <= x1 - x0; i++) {
            if (src[i]) {
                run = run < 0 ? i : run;
                dst[i] = lut[src[i]];
            } else if (run >= 0) {
                dark_cover(sy, x0 + run, x0 + i - 1);
                run = -1;
            }
        }
        if (run >= 0)
            dark_cover(sy, x0 + run, x1);
    }
}

/* Las letras (y lo chico con tramos): solo lo opaco, sin preguntar píxel por píxel */
void fb_blit_mask_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, uint8_t color)
{
    if (!spans) {
        fb_blit_mask(px, w, h, x, y, color);
        return;
    }
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int sy = y + j, cx0 = s_clip_x0[sy], cx1 = s_clip_x1[sy];
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[j]), *end = (const uint16_t *)(spans + ofs[j + 1]);
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (; r < end; r += 2) {
            int a = x + r[0], b = a + r[1] - 1;
            if (a < cx0) a = cx0;
            if (b > cx1) b = cx1;
            if (a <= b) {
                dark_cover(sy, a, b);
                memset(dst + a, color, (size_t)(b - a + 1));
            }
        }
    }
}

void fb_blit_remap_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, const uint8_t lut[256])
{
    if (!spans) {
        fb_blit_remap(px, w, h, x, y, lut);
        return;
    }
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int sy = y + j, cx0 = s_clip_x0[sy], cx1 = s_clip_x1[sy];
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[j]), *end = (const uint16_t *)(spans + ofs[j + 1]);
        const uint8_t *src = px + j * w;
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (; r < end; r += 2) {
            int a = x + r[0], b = a + r[1] - 1;
            if (a < cx0) a = cx0;
            if (b > cx1) b = cx1;
            dark_cover(sy, a, b);
            for (int i = a; i <= b; i++)
                dst[i] = lut[src[i - x]];
        }
    }
}

void fb_blit_mask(const uint8_t *px, int w, int h, int x, int y, uint8_t color)
{
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        const uint8_t *src = px + j * w + (x0 - x);
        uint8_t *dst = &s_px[sy * SCREEN_W + x0];
        for (int i = 0; i <= x1 - x0; i++)
            if (src[i])
                dst[i] = color;
    }
}

void fb_blit_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y)
{
    if (!spans) {
        fb_blit(px, w, h, x, y);
        return;
    }
    /* Entero afuera del recorte (con la pantalla partida, lo de la otra mitad): nada */
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int sy = y + j, cx0 = s_clip_x0[sy], cx1 = s_clip_x1[sy];
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[j]), *end = (const uint16_t *)(spans + ofs[j + 1]);
        const uint8_t *src = px + j * w;
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (; r < end; r += 2) {
            int a = x + r[0], b = a + r[1] - 1;
            if (a < cx0)
                a = cx0;
            if (b > cx1)
                b = cx1;
            if (a <= b) {
                dark_cover(sy, a, b);
                memcpy(dst + a, src + (a - x), (size_t)(b - a + 1));
            }
        }
    }
}

void fb_blit(const uint8_t *px, int w, int h, int x, int y)
{
    fb_blit_stride(px, w, w, h, x, y);
}

void fb_blit_spans_part(const uint8_t *px, const uint8_t *spans, int fw, int sx, int sy, int w, int h, int x, int y)
{
    if (!spans) {
        fb_blit_stride(px + sy * fw + sx, fw, w, h, x, y);
        return;
    }
    if (w <= 0 || h <= 0 || x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int dy = y + j, cx0 = s_clip_x0[dy], cx1 = s_clip_x1[dy], fr = sy + j;
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[fr]), *end = (const uint16_t *)(spans + ofs[fr + 1]);
        const uint8_t *src = px + fr * fw;
        uint8_t *dst = &s_px[dy * SCREEN_W];
        for (; r < end; r += 2) {
            int s0 = r[0], s1 = r[0] + r[1] - 1; /* columnas del cuadro, recortadas al pedazo */
            if (s0 < sx)
                s0 = sx;
            if (s1 > sx + w - 1)
                s1 = sx + w - 1;
            int a = x + (s0 - sx), b = x + (s1 - sx);
            if (a < cx0) {
                s0 += cx0 - a;
                a = cx0;
            }
            if (b > cx1)
                b = cx1;
            if (a <= b) {
                dark_cover(dy, a, b);
                memcpy(dst + a, src + s0, (size_t)(b - a + 1));
            }
        }
    }
}

void fb_blit_stride(const uint8_t *px, int stride, int w, int h, int x, int y)
{
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        const uint8_t *src = px + j * stride + (x0 - x);
        uint8_t *dst = &s_px[sy * SCREEN_W + x0];
        for (int i = 0; i <= x1 - x0; i++)
            if (src[i])
                dst[i] = src[i];
    }
}

void fb_blit_scaled_region(const uint8_t *px, int stride, int w, int h, int x, int y, int dw, int dh, int level)
{
    if (dw <= 0 || dh <= 0)
        return;
    const uint8_t *lut = level >= 0 && level < LIGHT_LEVELS - 1 ? g_light[level] : NULL;
    /* De qué columna sale cada una, calculado una vez (dividir en cada píxel
       era lo caro de los botones del HUD en la Pi) */
    int cols[SCREEN_W];
    int ncol = dw < SCREEN_W ? dw : SCREEN_W;
    for (int i = 0; i < ncol; i++)
        cols[i] = i * w / dw;
    for (int j = 0; j < dh; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + dw - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        /* (solo pisa: la oscuridad pendiente de lo transparente queda para la conversión; se marca lo pintado) */
        const uint8_t *src = px + (j * h / dh) * stride;
        uint8_t *dst = &s_px[sy * SCREEN_W];
        int run = -1;
        for (int dx = x0; dx <= x1; dx++) {
            uint8_t c = src[dx - x < ncol ? cols[dx - x] : (dx - x) * w / dw];
            if (c) {
                run = run < 0 ? dx : run;
                dst[dx] = lut ? lut[c] : c;
            } else if (run >= 0) {
                dark_cover(sy, run, dx - 1);
                run = -1;
            }
        }
        if (run >= 0)
            dark_cover(sy, run, x1);
    }
}

void fb_blit_scaled(const uint8_t *px, int w, int h, int x, int y, int dw, int dh, int level)
{
    fb_blit_scaled_region(px, w, w, h, x, y, dw, dh, level);
}

void fb_blit_rotated(const uint8_t *px, int w, int h, int cx, int cy, int size, float angle)
{
    if (size <= 0 || w <= 0 || h <= 0)
        return;
    /* Para cada píxel de destino, de qué punto del sprite sale (girando al revés) */
    float s = sinf(angle), c = cosf(angle), kx = (float)w / size, ky = (float)h / size;
    int r = (int)(size * 0.7072f) + 1; /* medio lado por raíz de 2: entra girado de cualquier forma */
    for (int j = -r; j <= r; j++) {
        int sy = cy + j;
        int x0 = cx - r, x1 = cx + r;
        if (!clip_span(sy, &x0, &x1))
            continue;
        uint8_t *dst = &s_px[sy * SCREEN_W];
        int run = -1; /* (como fb_blit_scaled: se marca lo pintado) */
        for (int dx = x0; dx <= x1; dx++) {
            float ox = (float)(dx - cx) + 0.5f, oy = (float)j + 0.5f;
            int u = (int)floorf((ox * c + oy * s) * kx + w * 0.5f);
            int v = (int)floorf((-ox * s + oy * c) * ky + h * 0.5f);
            uint8_t col = u < 0 || v < 0 || u >= w || v >= h ? 0 : px[v * w + u];
            if (col) {
                run = run < 0 ? dx : run;
                dst[dx] = col;
            } else if (run >= 0) {
                dark_cover(sy, run, dx - 1);
                run = -1;
            }
        }
        if (run >= 0)
            dark_cover(sy, run, x1);
    }
}

void fb_blit_blend(const uint8_t *px, int w, int h, int x, int y, int mode)
{
    const uint8_t *t = mode >= 0 && mode < BLEND_COUNT ? g_blend[mode] : NULL;
    if (!t) {
        fb_blit(px, w, h, x, y);
        return;
    }
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        const uint8_t *src = px + j * w + (x0 - x);
        uint8_t *dst = &s_px[sy * SCREEN_W + x0];
        for (int i = 0; i <= x1 - x0; i++)
            if (src[i])
                dst[i] = t[src[i] * 256 + dst[i]];
    }
}

void fb_blit_blend_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, int mode)
{
    fb_blit_cutaway(px,spans,w,h,x,y,mode,NULL,0);
}

void fb_blit_cutaway(const uint8_t *px,const uint8_t *spans,int w,int h,int x,int y,int mode,
                     const WallViewer *viewers,int count)
{
    int fade=mode-FB_FADE_BASE;
    /* Interpolate from the faintest palette blend to a clear surface. */
    int clear_fraction=0;
    if (!count && fade>28 && fade<=32) {
        if (fade==32) return;
        clear_fraction=fade-28;
        mode=FB_FADE_BASE+28;
    }
    if (count && (!spans || fade<=0 || fade>28)) {
        fb_blit_spans(px,spans,w,h,x,y);
        return;
    }
    static const int steps[]={-1,BLEND_87,BLEND_75,BLEND_62,BLEND_50,BLEND_37,BLEND_25,BLEND_12};
    int frac=0;
    const uint8_t *next=NULL;
    if (mode>=FB_FADE_BASE && mode<=FB_FADE_BASE+28) {
        int f=mode-FB_FADE_BASE;
        frac=f%4;
        if (frac) next=g_blend[steps[f/4+1]];
        mode=steps[f/4];
    }
    const uint8_t *t = mode >= 0 && mode < BLEND_COUNT ? g_blend[mode] : NULL;
    if (!t && !next) {
        fb_blit_spans(px, spans, w, h, x, y);
        return;
    }
    if (!spans) {
        if (t) fb_blit_blend(px, w, h, x, y, mode);
        else fb_blit(px, w, h, x, y);
        return;
    }
    if (x > s_clip_bx1 || x + w - 1 < s_clip_bx0 || y > s_clip_by1 || y + h - 1 < s_clip_by0)
        return;
    const uint32_t *ofs = (const uint32_t *)spans;
    int j0 = y < s_clip_by0 ? s_clip_by0 - y : 0, j1 = y + h > s_clip_by1 + 1 ? s_clip_by1 + 1 - y : h;
    for (int j = j0; j < j1; j++) {
        int sy = y + j, cx0 = s_clip_x0[sy], cx1 = s_clip_x1[sy];
        if (cx0 > cx1)
            continue;
        const uint16_t *r = (const uint16_t *)(spans + ofs[j]), *end = (const uint16_t *)(spans + ofs[j + 1]);
        const uint8_t *src = px + j * w;
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (; r < end; r += 2) {
            int a = x + r[0], b = a + r[1] - 1;
            if (a < cx0) a = cx0;
            if (b > cx1) b = cx1;
            dark_resolve(sy, a, b);
            if (count) {
                /* Same screen-space feather on every tile and layer. The nearest
                   viewer wins, so overlapping windows never double the fade. */
                for (int i=a;i<=b;i++) {
                    int best=152*152;
                    for (int k=0;k<count;k++) {
                        int dx=i-viewers[k].x, dy=sy-viewers[k].y+34;
                        int d=dx*dx+dy*dy*2;
                        if (d<best) best=d;
                    }
                    int f=0;
                    if (best<=66*66) f=fade;
                    else if (best<152*152) {
                        float u=(152*152-best)/(float)(152*152-66*66);
                        f=(int)(fade*u*u*(3.f-2.f*u)+.5f);
                    }
                    int threshold=(((i-x)^j)&1)*2+(j&1);
                    int idx=steps[f/4+(threshold<f%4)];
                    const uint8_t *mix=idx<0?NULL:g_blend[idx];
                    dst[i]=mix?mix[src[i-x]*256+dst[i]]:src[i-x];
                }
            } else if (clear_fraction) {
                for (int i=a;i<=b;i++)
                    if ((((i-x)^j)&1)*2+(j&1)>=clear_fraction)
                        dst[i]=t[src[i-x]*256+dst[i]];
            } else if (next) {
                for (int i=a;i<=b;i++) {
                    int threshold=(((i-x)^j)&1)*2+(j&1);
                    const uint8_t *mix=threshold<frac?next:t;
                    dst[i]=mix?mix[src[i-x]*256+dst[i]]:src[i-x];
                }
            } else {
                for (int i = a; i <= b; i++)
                    dst[i] = t[src[i - x] * 256 + dst[i]];
            }
        }
    }
}

/* Aclara un rectángulo (el destello de un rayo): cada color pasa al de la
   paleta más parecido a él con un 15% (nivel 1) o un 30% (nivel 2) más de
   luz. Las tablas se arman la primera vez y de nuevo si cambia la paleta. */
void fb_brighten_rect(int x, int y, int w, int h, int level)
{
    static uint8_t table[2][256];
    static uint32_t built_for = 0;
    uint32_t sum = 1;
    for (int i = 0; i < 256; i++)
        sum = sum * 31u + g_fb.pal[i];
    if (sum != built_for) {
        for (int l = 0; l < 2; l++)
            for (int i = 0; i < 256; i++) {
                float k = l ? 1.30f : 1.15f;
                int add = l ? 24 : 12;
                uint32_t c = g_fb.pal[i];
                int r = (int)(((c >> 16) & 0xFF) * k) + add, g = (int)(((c >> 8) & 0xFF) * k) + add;
                int b = (int)((c & 0xFF) * k) + add;
                r = r > 255 ? 255 : r;
                g = g > 255 ? 255 : g;
                b = b > 255 ? 255 : b;
                table[l][i] = (uint8_t)fb_nearest_color(0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b);
            }
        table[0][0] = table[1][0] = 0; /* el negro del fondo queda negro */
        built_for = sum;
    }
    const uint8_t *t = table[level >= 2 ? 1 : 0];
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (int i = x0; i <= x1; i++)
            dst[i] = t[dst[i]];
    }
}

void fb_blend_rect(int x, int y, int w, int h, uint8_t color, int mode)
{
    const uint8_t *t = mode >= 0 && mode < BLEND_COUNT ? g_blend[mode] : NULL;
    for (int j = 0; j < h; j++) {
        int sy = y + j;
        int x0 = x, x1 = x + w - 1;
        if (!clip_span(sy, &x0, &x1))
            continue;
        dark_resolve(sy, x0, x1);
        uint8_t *dst = &s_px[sy * SCREEN_W];
        for (int i = x0; i <= x1; i++)
            dst[i] = t ? t[color * 256 + dst[i]] : color;
    }
}

/* ---- Capas guardadas entre cuadros ---- */

static uint8_t *s_layer_tmp; /* donde se dibujan las franjas nuevas antes de pasarlas a la capa */

size_t video_light_bytes(void)
{
    return sizeof s_dark + sizeof s_umask + sizeof s_level_of + sizeof s_level_r +
           sizeof s_level_r2 + sizeof g_light + (g_blend[BLEND_SPELL]?65536:0);
}

size_t video_floor_temp_bytes(void)
{
    return s_layer_tmp ? SCREEN_MAX_W * SCREEN_MAX_H : 0;
}

static inline int wrap_mod(int v, int n)
{
    v %= n;
    return v < 0 ? v + n : v;
}

/* El tramo x0..x1 de la fila y de un búfer del tamaño de la pantalla, a la
   capa (to_layer) o de la capa al búfer: la fila de la capa da la vuelta */
static void layer_row(const FbLayer *l, uint8_t *buf, int y, int x0, int x1, int to_layer)
{
    uint8_t *lrow = l->px + wrap_mod(y + l->wy, SCREEN_H) * SCREEN_W;
    int lx = wrap_mod(x0 + l->wx, SCREEN_W), n = x1 - x0 + 1, first = SCREEN_W - lx < n ? SCREEN_W - lx : n;
    uint8_t *b = buf + y * SCREEN_W + x0;
    if (to_layer) {
        memcpy(lrow + lx, b, (size_t)first);
        if (n > first)
            memcpy(lrow, b + first, (size_t)(n - first));
    } else {
        memcpy(b, lrow + lx, (size_t)first);
        if (n > first)
            memcpy(b + first, lrow, (size_t)(n - first));
    }
}

void fb_layer_update(FbLayer *l, int wx, int wy, int redraw, void (*draw)(void *ctx), void *ctx)
{
    if (!l->px)
        l->px = malloc((size_t)SCREEN_MAX_W * SCREEN_MAX_H);
    if (!s_layer_tmp)
        s_layer_tmp = malloc((size_t)SCREEN_MAX_W * SCREEN_MAX_H);
    if (!l->px || !s_layer_tmp) { /* sin memoria: directo en la pantalla, como siempre */
        fb_fill_clip(0);
        draw(ctx);
        return;
    }
    /* Lo que entra desde el último cuadro: una franja de filas (arriba o
       abajo) y una de columnas (a un costado) en las filas que quedan */
    int rect[2][4], nr = 0, dx = wx - l->wx, dy = wy - l->wy;
    if (redraw || !l->valid || l->width != SCREEN_W || l->height != SCREEN_H ||
        abs(dx) >= SCREEN_W || abs(dy) >= SCREEN_H) {
        rect[nr][0] = 0, rect[nr][1] = 0, rect[nr][2] = SCREEN_W - 1, rect[nr][3] = SCREEN_H - 1, nr++;
    } else {
        int ry0 = 0, ry1 = SCREEN_H - 1;
        if (dy > 0) {
            rect[nr][0] = 0, rect[nr][1] = SCREEN_H - dy, rect[nr][2] = SCREEN_W - 1, rect[nr][3] = SCREEN_H - 1, nr++;
            ry1 = SCREEN_H - dy - 1;
        } else if (dy < 0) {
            rect[nr][0] = 0, rect[nr][1] = 0, rect[nr][2] = SCREEN_W - 1, rect[nr][3] = -dy - 1, nr++;
            ry0 = -dy;
        }
        if (dx > 0)
            rect[nr][0] = SCREEN_W - dx, rect[nr][1] = ry0, rect[nr][2] = SCREEN_W - 1, rect[nr][3] = ry1, nr++;
        else if (dx < 0)
            rect[nr][0] = 0, rect[nr][1] = ry0, rect[nr][2] = -dx - 1, rect[nr][3] = ry1, nr++;
    }
    l->wx = wx;
    l->wy = wy;
    l->width = SCREEN_W;
    l->height = SCREEN_H;
    l->valid = 1;
    if (nr) {
        static int16_t keep_x0[SCREEN_MAX_H], keep_x1[SCREEN_MAX_H];
        memcpy(keep_x0, s_clip_x0, sizeof keep_x0);
        memcpy(keep_x1, s_clip_x1, sizeof keep_x1);
        uint8_t *keep_px = s_px;
        int keep_ndark = s_ndark;
        s_px = s_layer_tmp;
        s_ndark = 0; /* la oscuridad pendiente es de la pantalla, no de la capa */
        for (int r = 0; r < nr; r++) {
            const int *q = rect[r];
            for (int y = 0; y < SCREEN_H; y++) {
                int in = y >= q[1] && y <= q[3];
                s_clip_x0[y] = (int16_t)(in ? q[0] : 1);
                s_clip_x1[y] = (int16_t)(in ? q[2] : 0);
            }
            clip_update_bounds();
            fb_fill_clip(0);
            draw(ctx);
            for (int y = q[1]; y <= q[3]; y++)
                layer_row(l, s_layer_tmp, y, q[0], q[2], 1);
        }
        s_px = keep_px;
        s_ndark = keep_ndark;
        memcpy(s_clip_x0, keep_x0, sizeof keep_x0);
        memcpy(s_clip_x1, keep_x1, sizeof keep_x1);
        clip_update_bounds();
    }
    /* La capa en la pantalla, dentro del recorte */
    for (int y = s_clip_by0; y <= s_clip_by1; y++) {
        int x0 = s_clip_x0[y], x1 = s_clip_x1[y];
        if (x0 > x1)
            continue;
        dark_cover(y, x0, x1);
        layer_row(l, s_px, y, x0, x1, 0);
    }
}
