#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>
#include <stddef.h>

/* Resolución de Lord of Destruction. Todo se dibuja en un framebuffer de
   8 bits con paleta, igual que el juego original: es barato para la Pi 3B. */
#define SCREEN_BASE_W 800
#define SCREEN_BASE_H 600
/* Shared logical dimensions stay unchanged. Only individual desktop
   world views need the larger backing store for 720p / 1440p. */
#ifdef __ANDROID__
#define SCREEN_LOGICAL_MAX_W 1280
#else
#define SCREEN_LOGICAL_MAX_W 1064
#endif
#define SCREEN_LOGICAL_MAX_H 1200
#if defined(D2_PORTMASTER) || defined(__EMSCRIPTEN__)
#define SCREEN_MAX_W SCREEN_LOGICAL_MAX_W
#define SCREEN_MAX_H SCREEN_LOGICAL_MAX_H
#else
#define SCREEN_MAX_W 1280
#define SCREEN_MAX_H 1440
#endif
enum { FX_FAST, FX_CLASSIC, FX_ENHANCED, FX_COUNT };
extern int s_atmosphere;
extern int g_screen_width;
extern int g_screen_height;
#define SCREEN_W g_screen_width
#define SCREEN_H g_screen_height

typedef struct {
    uint8_t  px[SCREEN_MAX_W * SCREEN_MAX_H];
    uint32_t pal[256]; /* ARGB8888 */
} Framebuffer;

extern Framebuffer g_fb;

/* Colores con nombre para la interfaz y los gráficos provisorios: 16 rampas
   de 16 tonos. Con la paleta de Diablo II cada uno se traduce al índice más
   parecido, así el mismo código sirve con las dos paletas. */
enum { R_GRAY, R_GRASS, R_DIRT, R_STONE, R_WOOD, R_SKIN, R_RED, R_BLUE, R_GOLD, R_CLOTH, R_BUTTON_GREEN, R_BUTTON_RED, R_BUTTON_BLUE, R_BUTTON_YELLOW, R_PARTY_PURPLE, R_PARTY_CYAN };
extern uint8_t g_col[256];
extern uint8_t g_ps_symbol_color[4]; /* Cross, Circle, Square, Triangle */
#define COL(r, s) (g_col[(r) * 16 + (s)])

/* Tablas de luz: g_light[nivel][color], nivel 0 = negro, 31 = sin cambio */
#define LIGHT_LEVELS 32
extern uint8_t g_light[LIGHT_LEVELS][256];
int fb_nearest_color(uint32_t argb);

/* Colores de texto de pal.pl2: g_text_shift[color][píxel de la fuente].
   0 blanco, 1 rojo, 2 verde, 3 azul, 4 dorado, 5 gris, 6 negro, 7 beige,
   8 naranja, 9 amarillo, 10 verde oscuro, 11 violeta, 12 verde claro */
#define TEXT_COLORS 13
extern uint8_t  g_text_shift[TEXT_COLORS][256];

/* Mezclas de pal.pl2: g_blend[modo][sprite * 256 + fondo]. Los efectos de luz
   (explosiones, flechas de fuego) se suman al fondo; los paneles a medias
   dejan ver el juego. */
enum { BLEND_25, BLEND_50, BLEND_75, BLEND_ADD, BLEND_MUL, BLEND_12, BLEND_37, BLEND_62, BLEND_87, BLEND_SPELL, BLEND_COUNT };
extern uint8_t *g_blend[BLEND_COUNT];
void fb_soft_line(int x0,int y0,int x1,int y1,uint8_t c,int mode);
extern uint32_t g_text_rgb[TEXT_COLORS];

int  video_init(int headless, int fullscreen, int scale);
#if defined(_WIN32) || (defined(__linux__) && defined(__x86_64__) && !defined(D2_PORTMASTER))
#define D2_DESKTOP_CURSOR 1
void video_mouse_visible(int visible);
#endif
void video_shutdown(void);
int  video_has_vsync(void);
/* Capture a split viewport before reducing it to the shared logical canvas. */
int video_pixel_size(int x, int y, int width, int height, int output_w, int output_h,
                     int *view_w, int *view_h);
void video_capture_pane(int x, int y, int width, int height);
void video_present(void);
void video_set_battery_visible(int visible);
int  video_battery_visible(void);
int  video_battery_width(void);
void video_draw_battery(void);
void video_text_view(int x, int y, int width, int height, int output_width, int output_height);
int video_text_position(int *x, int *y, int *zoom, int width, int height, int align);
int video_text_mark(void);
void video_text_rollback(int mark);
int video_text_glyph(const uint8_t *pixels, int width, int height, int x, int y, int zoom,
                     const uint8_t *lut, int solid);
void video_set_graphics(int scanlines, int curvature, int fill, int brightness, int color_filter, int scaling);
enum { SCALE_SHARP, SCALE_PIXEL, SCALE_SMOOTH, SCALE_COUNT };
#if defined(D2_PORTMASTER) || defined(__EMSCRIPTEN__) || defined(D2_TOUCH)
#define SCALE_DEFAULT SCALE_SHARP
#else
#define SCALE_DEFAULT SCALE_PIXEL
#endif
void video_map_mouse(int *x, int *y);
void video_refresh_scaling(void);
double video_upload_ms(void); /* cuánto tardó la última subida del cuadro a la GPU */
void video_set_565(int on);    /* textura de 16 bits (más rápida en la Pi) o de 32 */
int  video_is_565(void);
enum { MEM_W=1200, MEM_PHOTO_X=24, MEM_PHOTO_Y=68, MEM_PHOTO_W=564, MEM_PHOTO_H=285,
       MEM_LIST_Y=650, MEM_BAND=1175 };
int video_export_memorial(const char *bmp,const char *path);
int  video_memorial(const char *path, int height, int (*portrait)(void *,uint8_t *), void (*draw)(void *, int, int), void *context);
int  video_save_bmp(const char *path);
void video_grab_argb(uint32_t *dst); /* el cuadro de ahora en ARGB (para grabar un video) */
enum { RECORD_IDLE, RECORD_ACTIVE, RECORD_FINISHING, RECORD_SAVED, RECORD_LIMIT, RECORD_SLOW, RECORD_FAILED };
int  video_record_status(void);
int  video_record_start(void);
void video_record_stop(void);
void video_record_frame(void);
void video_record_shutdown(void);
void video_toggle_fullscreen(void);  /* F11 o Alt+Enter */


/* Cinemáticas: una textura YUV 4:2:0 de w x h que se dibuja en toda la
   ventana sin deformarse (video_movie_frame con y en NULL redibuja el
   último cuadro). video_movie_end vuelve a la pantalla del juego. */
int  video_movie_begin(int w, int h);
void video_movie_frame(const uint8_t *y, int ys, const uint8_t *u, int us, const uint8_t *v, int vs);
void video_movie_end(void);
void video_movie_hint(const char *text);
void video_movie_shot(const char *path); /* guarda el próximo cuadro como BMP (D2_CINEMA_SHOT) */

void pal_init_placeholder(void);
int  pal_load_d2(const char *act); /* "act1".."act5"; 0 si cargó */
/* Los menús usan los colores de palette/units (sin tablas propias: las
   tablas de luz y de texto quedan las del acto) */
int  pal_load_menu(void);

/* Recorte por fila: cada línea de pantalla tiene un rango [x0, x1] visible.
   Sirve para partir la pantalla en dos con una línea en cualquier ángulo. */
void clip_reset(void);
void clip_half_plane(float cx, float cy, float nx, float ny, int side);
/* El rectángulo que ocupa el recorte actual; 0 si no queda nada visible */
int  clip_bounds(int *x0, int *y0, int *x1, int *y1);

void fb_clear(uint8_t c);
void fb_fill_clip(uint8_t c);
void fb_hline(int x0, int x1, int y, uint8_t c);
void fb_vline(int x, int y0, int y1, uint8_t c);
void fb_fill_rect(int x, int y, int w, int h, uint8_t c);
void fb_line(int x0, int y0, int x1, int y1, uint8_t c);
void fb_diamond(int cx, int cy, int hw, int hh, uint8_t fill, uint8_t edge);
void fb_block(int cx, int cy, int hw, int hh, int height, uint8_t top, uint8_t left, uint8_t right);
void fb_ellipse(int cx, int cy, int rx, int ry, uint8_t c);
void fb_shade_ellipse(int cx, int cy, int rx, int ry, int level);
void fb_shade_rect(int x, int y, int w, int h, int level); /* oscurece (fondos de paneles) */

/* Oscuridad de cuevas: todo se oscurece salvo alrededor de cada luz (lx, ly),
   cada una con su radio lr en píxeles (elíptico como el piso isométrico): los
   jugadores y lo que alumbra (proyectiles con Light, efectos con Radius).
   Solo afecta las filas 0..max_y. */
void fb_light_mask(const int *lx, const int *ly, const int *lr, int n, int max_y);
enum { FB_FIRELIGHT_MAX = 8 };
const uint8_t *fb_firelight_palette(int intensity);
/* Al empezar cada cuadro: sin oscuridad pendiente (se aplica al convertirlo) */
void fb_frame_begin(void);
size_t video_light_bytes(void);
size_t video_floor_temp_bytes(void);
void fb_copy_view(uint8_t *dst, int pitch, int x, int w, int h);
void fb_draw_hud_view(int x, int width, int source_w, void (*draw)(void *), void *context);

/* Una capa del tamaño de la pantalla que se guarda entre cuadros (el piso del
   mapa): al moverse la cámara solo se dibuja lo que entra. wx, wy: el píxel
   del mundo que va en la esquina de arriba a la izquierda de la pantalla.
   fb_layer_update llama a draw(ctx) con el recorte puesto en cada franja
   nueva (y el fondo en 0), como si dibujara en la pantalla, y después copia
   la capa a la pantalla dentro del recorte actual. Con redraw (el mapa
   cambió) la dibuja entera. */
typedef struct {
    uint8_t *px; /* de a pedazos: el píxel del mundo (wx, wy) va en (wx mod ancho, wy mod alto) */
    int      valid, wx, wy, width, height;
} FbLayer;
void fb_layer_update(FbLayer *l, int wx, int wy, int redraw, void (*draw)(void *ctx), void *ctx);
/* Banco de pruebas: convierte el cuadro (con su oscuridad) como para la GPU; ms */
double video_convert_bench(void);

/* Una de las 111 tablas de tonos de pal.pl2 (HueVariations), la que dice el
   colorshift de states.txt: 108 el frío, 104 el veneno. NULL si no hay. */
const uint8_t *fb_hue(int i);

/* Copia una imagen de 8 bits; el índice 0 es transparente. Con stride: un
   pedazo de una imagen más ancha (las filas de origen están a `stride`) */
void fb_blit_stride(const uint8_t *px, int stride, int w, int h, int x, int y);
/* Un pedazo (sx, sy, w, h) de un cuadro de ancho fw, por sus tramos opacos */
void fb_blit_spans_part(const uint8_t *px, const uint8_t *spans, int fw, int sx, int sy, int w, int h, int x, int y);
void fb_blit(const uint8_t *px, int w, int h, int x, int y);
/* Igual, pero copiando los tramos opacos (spans_build): mucho más rápido.
   Sin tramos (NULL) dibuja como fb_blit. */
void fb_blit_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y);

/* Usa la imagen como máscara: oscurece lo que hay debajo (sombras) */
void fb_blit_shade(const uint8_t *px, int w, int h, int x, int y, int level);
/* Dibujo achicado o agrandado a dw x dh; con level < LIGHT_LEVELS - 1 sale
   oscurecido con esa tabla de luz (íconos que todavía no se pueden usar) */
void fb_blit_scaled(const uint8_t *px, int w, int h, int x, int y, int dw, int dh, int level);
void fb_blit_scaled_region(const uint8_t *px, int stride, int w, int h, int x, int y, int dw, int dh, int level);
/* Escalado a size x size y girado `angle` radianes en el plano, centrado en (cx, cy) */
void fb_blit_rotated(const uint8_t *px, int w, int h, int cx, int cy, int size, float angle);
void fb_blit_blend(const uint8_t *px, int w, int h, int x, int y, int mode); /* BLEND_* */
void fb_blit_shade_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, int level);
/* Foreground opacity in 1/32 increments, interpolated between palette tables. */
#define FB_FADE_BASE 128
typedef struct { int x,y; } WallViewer;
void fb_blit_cutaway(const uint8_t *px,const uint8_t *spans,int w,int h,int x,int y,int mode,
                     const WallViewer *viewers,int count);
void fb_blit_blend_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, int mode); /* por tramos */
void fb_blend_rect(int x, int y, int w, int h, uint8_t color, int mode);       /* tinte translúcido */
void fb_brighten_rect(int x, int y, int w, int h, int level);                 /* aclara (1 o 2) */

/* Copia pasando cada píxel por una tabla (colores de texto, tintes) */
void fb_blit_remap(const uint8_t *px, int w, int h, int x, int y, const uint8_t lut[256]);

/* Dibuja la silueta de la imagen en un solo color */
void fb_blit_mask(const uint8_t *px, int w, int h, int x, int y, uint8_t color);
/* Lo mismo que fb_blit_mask y fb_blit_remap, recorriendo los tramos opacos (spans_build) */
void fb_blit_mask_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, uint8_t color);
void fb_blit_remap_spans(const uint8_t *px, const uint8_t *spans, int w, int h, int x, int y, const uint8_t lut[256]);

#endif
