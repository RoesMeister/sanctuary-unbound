#include "controls.h"
#include "lang.h"

#include "audio.h"
#include "font.h"
#include "ui.h"
#include "video.h"

#include <SDL.h>

#include <stdio.h>
#include <string.h>

/* La pantalla de controles: lo que hace cada botón del joystick (input.c,
   on_button y on_axis) y cada tecla de los dos jugadores (on_key y el
   teclado mantenido de input_poll). Si se cambia un control allá, va acá. */

enum { TAB_PAD, TAB_KEYS, TAB_MAPPING, TAB_COUNT };
static const char *const k_tabs[TAB_COUNT] = { "JOYSTICK", "TECLADO", "BUTTON MAPPING" };
static const int k_tab_order[] = { TAB_PAD, TAB_MAPPING, TAB_KEYS };
static int s_tab;
static int s_mapping_row, s_mapping_wait;
static KeyboardControls s_keyboard;

void controls_open_at(int tab)
{
    s_tab = tab >= 0 && tab < TAB_COUNT ? tab : TAB_PAD;
    s_mapping_wait = 0;
    s_mapping_row = 0;
    s_keyboard = (KeyboardControls){0};
}

void controls_open(void)
{
    controls_open_at(input_num_pads() > 0 ? TAB_PAD : TAB_KEYS); /* lo que tiene a mano */
}

static int tab_width(void)
{
    int width = (SCREEN_W - 108) / TAB_COUNT;
    return width < 218 ? width : 218;
}

int controls_tick(const InputState *in)
{
    if (s_tab == TAB_KEYS && s_keyboard.waiting) {
        controls_keyboard_tick(&s_keyboard, in, 0, SCREEN_W);
        return 1;
    }
    if (s_tab == TAB_MAPPING && s_mapping_wait) {
        if (in->mapping_button) {
            input_mapping_swap(s_mapping_row, in->mapping_button - 1);
            s_mapping_wait = 0;
        } else if (in->escape || in->menu_left)
            s_mapping_wait = 0;
        return 1;
    }
    if (in->menu_back || in->escape || in->start || in->player[0].back || in->player[1].back)
        return 0;
    if (in->mouse_pressed && in->mouse_y >= 58 && in->mouse_y < 86) {
        int width = tab_width(), left = (SCREEN_W - width * TAB_COUNT - 24) / 2;
        int offset = in->mouse_x - left;
        int position = offset / (width + 12);
        if (offset >= 0 && position < TAB_COUNT && offset % (width + 12) < width) {
            s_tab = k_tab_order[position];
            return 1;
        }
    }
    int shoulder = input_mapping_shoulder(in->mapping_button);
    int direction = shoulder ? shoulder : in->menu_right - in->menu_left;
    if (direction) {
        int position = s_tab == TAB_PAD ? 0 : s_tab == TAB_MAPPING ? 1 : 2;
        s_tab = k_tab_order[(position + direction + TAB_COUNT) % TAB_COUNT];
        audio_play_name("cursor_pass", AUDIO_NOPOS, AUDIO_NOPOS);
        return 1;
    }
    if (s_tab == TAB_MAPPING) {
        int step = in->menu_down - in->menu_up;
        s_mapping_row = (s_mapping_row + step + CONTROLS_MAPPING_ROWS) % CONTROLS_MAPPING_ROWS;
        int clicked = 0;
        if (in->mouse_pressed && in->mouse_x >= 108 && in->mouse_x < SCREEN_W - 108 && in->mouse_y >= 100) {
            int row = (in->mouse_y - 100) / 33;
            if (row < CONTROLS_MAPPING_ROWS && (in->mouse_y - 100) % 33 < 30) {
                s_mapping_row = row;
                clicked = 1;
            }
        }
        if (clicked || in->confirm) {
            if (s_mapping_row == CONTROLS_STYLE)
                input_mapping_set_style((input_mapping_default_style() + 1) % PAD_STYLE_COUNT);
            else if (s_mapping_row == CONTROLS_STICKLESS)
                input_stickless_set_default((input_stickless_default() + 2) % PAD_STICK_MODE_COUNT);
            else if (s_mapping_row == CONTROLS_RESET_MAPPING)
                input_mapping_reset();
            else
                s_mapping_wait = 1;
        }
        return 1;
    }
    if (s_tab == TAB_PAD && in->confirm)
        s_tab = TAB_MAPPING;
    if (s_tab == TAB_KEYS)
        controls_keyboard_tick(&s_keyboard, in, 0, SCREEN_W);
    return 1;
}

/* ---- Dibujo ---- */

static void frame_rect(int x, int y, int w, int h, uint8_t c)
{
    fb_hline(x, x + w - 1, y, c);
    fb_hline(x, x + w - 1, y + h - 1, c);
    fb_vline(x, y, y + h - 1, c);
    fb_vline(x + w - 1, y, y + h - 1, c);
}

/* El texto en `w` de ancho (si no entra, con la letra chica), a la izquierda o a la derecha */
static void text_fit(int x, int y, int w, const char *s, int scale, uint8_t c, int right)
{
    char shortened[128];
    if (w <= 0)
        return;
    if (font_width(s, scale) > w)
        scale = font_fit(s, scale, w);
    s = font_shorten(s, scale, w, shortened, sizeof shortened);
    int tw = font_width(s, scale);
    font_draw(right ? x + w - tw : x, y + (font_height(2) - font_height(scale)) / 2, s, scale, c);
}

static void disc(int cx, int cy, int r, uint8_t edge, uint8_t fill)
{
    fb_ellipse(cx, cy, r, r, edge);
    fb_ellipse(cx, cy, r - 2, r - 2, fill);
}

/* Rectángulo de puntas redondas (los gatillos, los hombros, Select y Start) */
static void pill(int x, int y, int w, int h, uint8_t edge, uint8_t fill)
{
    int r = h / 2;
    fb_ellipse(x + r, y + r, r, r, edge);
    fb_ellipse(x + w - r - 1, y + r, r, r, edge);
    fb_fill_rect(x + r, y, w - 2 * r, h, edge);
    fb_ellipse(x + r, y + r, r - 2, r - 2, fill);
    fb_ellipse(x + w - r - 1, y + r, r - 2, r - 2, fill);
    fb_fill_rect(x + r, y + 2, w - 2 * r, h - 4, fill);
}

static void text_centered_v(int cx, int cy, const char *s, int scale, uint8_t c)
{
    font_draw_centered(cx, cy - font_height(scale) / 2, s, scale, c);
}

/* Los colores de A, B, X e Y (verde, rojo, azul y amarillo, como en el joystick) */
static const int k_face_ramp[4] = { R_GRASS, R_RED, R_BLUE, R_GOLD };

static void face_button(int cx, int cy, int r, const char *letter)
{
    int symbol = (unsigned char)letter[0] >= 0x80;
    int ramp = symbol ? R_STONE : k_face_ramp[letter[0] == 'A' ? 0 : letter[0] == 'B' ? 1 :
                                             letter[0] == 'X' ? 2 : 3];
    disc(cx, cy, r, COL(ramp, symbol ? 4 : 14), COL(ramp, 8));
    fb_ellipse(cx - r / 3, cy - r / 3, r / 3, r / 4, COL(ramp, symbol ? 6 : 11));
    text_centered_v(cx, cy, letter, 1, COL(R_GRAY, 15));
}

static void dpad(int cx, int cy, int arm, int half, uint8_t edge, uint8_t fill)
{
    fb_fill_rect(cx - half - 1, cy - arm - 1, 2 * half + 3, 2 * arm + 3, edge);
    fb_fill_rect(cx - arm - 1, cy - half - 1, 2 * arm + 3, 2 * half + 3, edge);
    fb_fill_rect(cx - half + 1, cy - arm + 1, 2 * half - 1, 2 * arm - 1, fill);
    fb_fill_rect(cx - arm + 1, cy - half + 1, 2 * arm - 1, 2 * half - 1, fill);
}

static void stick(int cx, int cy, int r)
{
    disc(cx, cy, r, COL(R_GRAY, 9), COL(R_GRAY, 1));
    disc(cx, cy, r - 5, COL(R_GRAY, 7), COL(R_GRAY, 4));
    fb_ellipse(cx - 2, cy - 3, (r - 5) / 2, (r - 5) / 3, COL(R_GRAY, 6));
}

/* El joystick: el cuerpo, una vez más grande (el borde) y otra adentro */
static void pad_body(int ox, int oy, int grow, uint8_t c)
{
    fb_ellipse(ox, oy - 4, 112 + grow, 46 + grow, c);
    fb_ellipse(ox - 76, oy + 26, 46 + grow, 62 + grow, c);
    fb_ellipse(ox + 76, oy + 26, 46 + grow, 62 + grow, c);
}

/* Cada botón: dónde está en el dibujo, de qué lado va su explicación, a qué altura y qué dice */
enum { BADGE_TEXT, BADGE_MAPPED, BADGE_STICK, BADGE_DPAD };
typedef struct {
    int         ax, ay; /* el punto del joystick (relativo al centro) */
    int         right, y;
    int         badge, action; /* BADGE_*, and remappable action index */
    const char *name, *what;
} PadLabel;

static const PadLabel k_pad[] = {
    { -78, -62, 0, 136, BADGE_TEXT, 0, "LT", "Poción de maná" },
    { -73, -50, 0, 170, BADGE_MAPPED, 4, "LB", "Poción de vida" },
    { -70, -12, 0, 210, BADGE_STICK, 0, "", "Caminar y elegir en los menús" },
    { -58, 0, 0, 244, BADGE_MAPPED, 6, "L3", "Switch skill set" },
    { -44, 28, 0, 300, BADGE_DPAD, 0, "", "Pociones del cinturón (1 a 4)" },
    { -17, -10, 0, 356, BADGE_MAPPED, 9, "SELECT", "Pausa (con Start: salir)" },
    { 78, -62, 1, 136, BADGE_TEXT, 0, "R2", "Loot / Run while moving" },
    { 73, -50, 1, 170, BADGE_MAPPED, 5, "RB", "Automapa" },
    { 60, -27, 1, 204, BADGE_MAPPED, 3, "Y", "Habilidad 4 / siguiente panel" },
    { 43, -10, 1, 234, BADGE_MAPPED, 2, "X", "Habilidad 3 / mover un objeto" },
    { 77, -10, 1, 264, BADGE_MAPPED, 1, "B", "Habilidad 2 / volver" },
    { 60, 7, 1, 294, BADGE_MAPPED, 0, "A", "Atacar, levantar y hablar" },
    { 32, 40, 1, 330, BADGE_MAPPED, 7, "R3", "Weapon swap" },
    { 17, -10, 1, 362, BADGE_MAPPED, 8, "START", "Inventario y paneles" },
};

static const int k_face_offset[4][2] = { { 0, 17 }, { 17, 0 }, { -17, 0 }, { 0, -17 } };

static void draw_pad_faces(int x, int y, int style)
{
    for (int b = 0; b < 4; b++) {
        face_button(x + k_face_offset[b][0], y + k_face_offset[b][1], 9,
                    input_face_name(style, b));
    }
}

void controls_draw_pad(int x, int w, int style)
{
    const int ox = x + w / 2, oy = 262;
    const int side = w >= 650 ? 156 : 104;
    const uint8_t edge = COL(R_GRAY, 9), part = COL(R_GRAY, 3), line = COL(R_GOLD, 7);
    int mode = input_stickless();
    int stickless = mode == PAD_STICKLESS;
    int single = mode == PAD_SINGLE_STICK;
    /* Los gatillos y los hombros, detrás del cuerpo */
    pill(ox - 100, oy - 70, 44, 18, edge, part);
    pill(ox + 56, oy - 70, 44, 18, edge, part);
    pill(ox - 104, oy - 56, 62, 14, edge, COL(R_GRAY, 5));
    pill(ox + 42, oy - 56, 62, 14, edge, COL(R_GRAY, 5));
    pad_body(ox, oy, 3, COL(R_STONE, 11));
    pad_body(ox, oy, 0, COL(R_STONE, 3));
    fb_ellipse(ox, oy - 26, 84, 16, COL(R_STONE, 4)); /* el brillo de arriba */
    /* Las líneas hacia lo que hace cada uno (debajo de los botones) */
    for (unsigned k = 0; k < sizeof k_pad / sizeof k_pad[0]; k++) {
        const PadLabel *l = &k_pad[k];
        int bx = ox + (l->right ? side : -side), by = l->y + font_height(2) / 2;
        int ax = l->ax, ay = l->ay;
        if (stickless && (l->badge == BADGE_DPAD || l->badge == BADGE_STICK)) {
            ax = -59;
            ay = -10;
        }
        if (l->badge == BADGE_MAPPED) {
            int physical = input_mapping_physical_index(l->action);
            if (physical < 4) {
                ax = 60 + k_face_offset[physical][0];
                ay = -10 + k_face_offset[physical][1];
            } else {
                for (unsigned j = 0; j < sizeof k_pad / sizeof k_pad[0]; j++)
                    if (k_pad[j].badge == BADGE_MAPPED && k_pad[j].action == physical) {
                        ax = k_pad[j].ax;
                        ay = k_pad[j].ay;
                        break;
                    }
            }
            if (stickless && (physical == 4 || physical == 6 || physical == 7)) {
                ax = physical == 6 ? -72 : physical == 7 ? -46 : -59;
                ay = physical == 4 ? 3 : -10;
            }
            if (single && physical == 7) {
                ax = -15;
                ay = 28;
            }
        }
        fb_line(bx + (l->right ? -16 : 16), by, ox + ax, oy + ay, line);
        fb_ellipse(ox + ax, oy + ay, 2, 2, COL(R_GOLD, 13));
    }
    if (stickless) {
        dpad(ox - 59, oy - 10, 18, 6, edge, part);
    } else {
        stick(ox - 58, oy - 10, 18);
        if (!single)
            stick(ox + 32, oy + 28, 16);
        dpad(ox - 30, oy + 28, 15, 5, edge, part);
    }
    pill(ox - 26, oy - 14, 16, 8, edge, part); /* Select */
    pill(ox + 10, oy - 14, 16, 8, edge, part); /* Start */
    draw_pad_faces(ox + 60, oy - 10, style);
    /* El pentagrama del menú, girando en el medio */
    ui_frame_rotated("cursor/pentspin", 0, ox, oy - 32, 20, (float)SDL_GetTicks() * 0.0015f);

    /* Las explicaciones: la insignia del botón y lo que hace */
    for (unsigned k = 0; k < sizeof k_pad / sizeof k_pad[0]; k++) {
        const PadLabel *l = &k_pad[k];
        int bx = ox + (l->right ? side : -side), cy = l->y + font_height(2) / 2, half = 12;
        const char *description = l->what;
        if (stickless && l->badge == BADGE_STICK)
            description = "Poción de maná";
        else if (stickless && l->badge == BADGE_DPAD)
            description = "Caminar y elegir en los menús";
        else if (stickless && k == 0)
            description = "Pociones del cinturón (1 a 4)";
        switch (l->badge) {
        case BADGE_MAPPED: {
            const char *name = input_mapping_name(l->action);
            int physical = input_mapping_physical_index(l->action);
            if (physical < 4) {
                face_button(bx, cy, 11, name);
            } else {
                half = font_width(name, 1) / 2 + 7;
                pill(bx - half, cy - 8, half * 2, 16, edge, part);
                text_centered_v(bx, cy, name, 1, COL(R_GOLD, 15));
            }
            break;
        }
        case BADGE_STICK:
            if (stickless) {
                half = font_width("LB+Up", 1) / 2 + 7;
                pill(bx - half, cy - 8, half * 2, 16, edge, part);
                text_centered_v(bx, cy, "LB+Up", 1, COL(R_GRAY, 15));
            } else {
                stick(bx, cy, 12);
            }
            break;
        case BADGE_DPAD:
            dpad(bx, cy, 10, 3, edge, part);
            break;
        default: {
            const char *name = k == 0 && single ? "LT+Up" : k == 0 && stickless ? "LT+D-pad" : l->name;
            int w = font_width(name, 1) + 14;
            pill(bx - w / 2, cy - 8, w, 16, edge, part);
            text_centered_v(bx, cy, name, 1, COL(R_GRAY, 15));
            half = w / 2 > half ? w / 2 : half;
            break;
        }
        }
        if (l->right)
            text_fit(bx + half + 10, l->y, x + w - 12 - (bx + half + 10), description, 2, COL(R_GOLD, 12), 0);
        else
            text_fit(x + 12, l->y, bx - half - 10 - (x + 12), description, 2, COL(R_GOLD, 12), 1);
    }

    if (x != 0 || w != SCREEN_W || w < 700)
        return;

    /* Select con Y o X: directo a las habilidades o a los atributos */
    if (!stickless)
        font_draw_centered(SCREEN_W / 2, 388, "Start + X: atributos   Start + Y: habilidades   Start + R3: Chat", 1, COL(R_GOLD, 15)); /* (la letra grande no tiene "+") */

    /* En los paneles cambia lo que hacen */
    ui_box(40, 404, SCREEN_W - 80, 150);
    font_draw_centered(SCREEN_W / 2, 414, "EN EL INVENTARIO, LAS TIENDAS Y EL COFRE", 2, COL(R_GOLD, 15));
    static const struct { int b; const char *what; } k_panel[] = {
        { 0, "Tomar o dejar un objeto" },
        { 2, "A la mochila, al cubo o al cofre" },
        { 3, "Siguiente panel (habilidades, botones, ...)" },
        { 1, "Cerrar" },
    };
    for (unsigned k = 0; k < sizeof k_panel / sizeof k_panel[0]; k++) {
        int col = (int)k % 2, row = (int)k / 2, x = 70 + col * 340, y = 446 + row * 30;
        int physical = input_mapping_physical_index(k_panel[k].b);
        if (physical < 4)
            face_button(x, y + font_height(2) / 2, 10, input_face_name(style, physical));
        else
            font_draw_centered(x, y, input_mapping_name(k_panel[k].b), 1, COL(R_GRAY, 15));
        text_fit(x + 18, y, 300, k_panel[k].what, 2, COL(R_GRAY, 14), 0);
    }
    pill(70 - 14, 506, 28, 16, edge, part);
    text_centered_v(70, 514, "RB", 1, COL(R_GRAY, 15));
    text_fit(70 + 22, 506, 260, "Al suelo", 2, COL(R_GRAY, 14), 0);
    text_fit(400, 506, 330, "Cruceta: recorrer", 2, COL(R_GRAY, 14), 0);
    font_draw_centered(SCREEN_W / 2, 532, "Jugador 1: el primer joystick que se use   -   Jugador 2: el segundo", 1,
                       COL(R_STONE, 13));
}

enum { KEYBOARD_TOP = 124, KEYBOARD_STEP = 28, KEYBOARD_VISIBLE = 13, KEYBOARD_ROWS = KEY_ACTION_COUNT + 2 };

static int keyboard_first(const KeyboardControls *keys)
{
    return keys->row >= KEYBOARD_VISIBLE ? keys->row - KEYBOARD_VISIBLE + 1 : 0;
}

void controls_keyboard_tick(KeyboardControls *keys, const InputState *in, int x, int w)
{
    if (keys->waiting) {
        if (in->key_pressed == SDL_SCANCODE_ESCAPE || in->menu_back || in->player[0].back) {
            keys->waiting = keys->result = 0;
        } else if (in->key_pressed) {
            keys->result = input_keyboard_assign(keys->player, keys->row - 1, in->key_pressed);
            keys->waiting = keys->result == KEYMAP_IN_USE || keys->result == KEYMAP_RESERVED;
        }
        if (!keys->waiting)
            input_keyboard_capture(0);
        return;
    }
    int step = in->menu_down - in->menu_up;
    if (step) {
        keys->row = (keys->row + step + KEYBOARD_ROWS) % KEYBOARD_ROWS;
        keys->result = 0;
    }
    int clicked = 0;
    if (in->mouse_pressed && in->mouse_x >= x + 12 && in->mouse_x < x + w - 12 &&
        in->mouse_y >= KEYBOARD_TOP && in->mouse_y < KEYBOARD_TOP + KEYBOARD_VISIBLE * KEYBOARD_STEP) {
        int row = keyboard_first(keys) + (in->mouse_y - KEYBOARD_TOP) / KEYBOARD_STEP;
        if (row < KEYBOARD_ROWS) {
            keys->row = row;
            clicked = 1;
        }
    }
    if (!clicked && !in->confirm)
        return;
    keys->result = 0;
    if (keys->row == 0)
        keys->player = 1 - keys->player;
    else if (keys->row == KEYBOARD_ROWS - 1)
        keys->result = input_keyboard_reset(keys->player);
    else
        keys->waiting = input_keyboard_capture(1);
}

void controls_draw_keys(const KeyboardControls *keys, int x, int w)
{
    static const char *const labels[KEY_ACTION_COUNT] = {
        "Move Up", "Move Down", "Move Left", "Move Right", "RUN BUTTON",
        "Atacar, levantar y hablar", "Habilidad 2", "Habilidad 3", "Habilidad 4",
        "Belt Slot %d", "Belt Slot %d", "Belt Slot %d", "Belt Slot %d",
        "Inventario", "Árbol de habilidades", "Atributos", "Automapa",
        "Tirar el objeto", "Volver / cerrar", "Frases",
        "Life Potion", "Poción de maná", "Switch skill set", "Swap Weapon Set", "PAUSA"
    };
    int first = keyboard_first(keys);
    int end = first + KEYBOARD_VISIBLE;
    for (int row = first; row < end && row < KEYBOARD_ROWS; row++) {
        int y = KEYBOARD_TOP + (row - first) * KEYBOARD_STEP;
        int selected = row == keys->row;
        uint8_t c = COL(R_GOLD, selected ? 15 : 11);
        if (selected)
            frame_rect(x + 12, y, w - 24, KEYBOARD_STEP - 2, c);
        char player[48];
        char seat[40];
        snprintf(seat, sizeof seat, tr("PLAYER %d"), keys->player + 1);
        snprintf(player, sizeof player, "< %s >", seat);
        const char *label = row == 0 ? player : row == KEYBOARD_ROWS - 1 ? "Reset to Defaults" : labels[row - 1];
        char belt[48];
        if (row - 1 >= KEY_BELT_1 && row - 1 <= KEY_BELT_4) {
            snprintf(belt, sizeof belt, tr(label), row - KEY_BELT_1);
            label = belt;
        }
        const char *value = row > 0 && row < KEYBOARD_ROWS - 1 ?
                            (selected && keys->waiting ? "Press a key" : input_keyboard_name(keys->player, row - 1)) : "";
        int name_width = w / 3;
        text_fit(x + 24, y + 3, w - 56 - name_width, label, 3, c, 0);
        text_fit(x + w - 24 - name_width, y + 3, name_width, value, 3, c, 1);
    }
    const char *message = keys->result == KEYMAP_IN_USE ? "Key already in use" :
                          keys->result == KEYMAP_RESERVED ? "Reserved key" :
                          keys->result == KEYMAP_SAVE_FAILED ? "Could not save keyboard settings" :
                          keys->waiting ? "CANCELAR" : "Up / down: select    A: change    B: back";
    char cancel[80];
    if (keys->waiting && !keys->result) {
        snprintf(cancel, sizeof cancel, "Esc - %s", tr(message));
        message = cancel;
    }
    int y = KEYBOARD_TOP + KEYBOARD_VISIBLE * KEYBOARD_STEP + 25;
    font_draw_centered(x + w / 2, y, message, font_fit(message, 2, w - 24),
                       COL(keys->result ? R_RED : R_GOLD, 15));
}

const char *controls_mapping_label(int row)
{
    static const char *const labels[INPUT_MAPPING_COUNT] = {
        "Interact / Skill 1", "Back / Skill 2", "Swap / Sell / Skill 3", "Next panel / Skill 4",
        "Life Potion", "Automapa", "Switch skill set", "Swap Weapon Set",
        "Inventario", "PAUSA",
    };
    if (row == CONTROLS_STYLE)
        return "CONTROLLER STYLE";
    if (row == CONTROLS_STICKLESS)
        return "STICK LAYOUT";
    return row == CONTROLS_RESET_MAPPING ? "Reset to Defaults" : labels[row];
}

static void draw_mapping(void)
{
    int right = SCREEN_W - 108;
    for (int i = 0; i < CONTROLS_MAPPING_ROWS; i++) {
        int y = 105 + 33 * i;
        uint8_t c = COL(R_GOLD, i == s_mapping_row ? 15 : 11);
        if (i == s_mapping_row)
            frame_rect(108, y - 5, right - 108, 30, c);
        font_draw(128, y, controls_mapping_label(i), 3, c);
        const char *value = i == CONTROLS_STYLE ? input_mapping_style_name(input_mapping_default_style()) :
                            i == CONTROLS_STICKLESS ? input_stick_mode_name(input_stickless_default()) :
                            i >= INPUT_MAPPING_COUNT ? "" :
                            i == s_mapping_row && s_mapping_wait ? "Press a button" : input_mapping_name(i);
        text_fit(right - 152, y, 132, value, 2, c, 1);
    }
    char hint[112];
    if (s_mapping_wait)
        snprintf(hint, sizeof hint, "Press a new button. D-pad left: cancel");
    else
        snprintf(hint, sizeof hint, "Up / down: select    A: change    B: back");
    font_draw_centered(SCREEN_W / 2, 542, hint, 2, COL(R_GRAY, 15));
}

void controls_draw(void)
{
    fb_shade_rect(0, 0, SCREEN_W, SCREEN_H, 5);
    /* El título entre dos pentagramas */
    const char *title = "CONTROLES";
    int tw = font_width(title, 6);
    float a = (float)SDL_GetTicks() * 0.0015f;
    font_draw_centered(SCREEN_W / 2, 10, title, 6, COL(R_GOLD, 15));
    ui_frame_rotated("cursor/pentspin", 0, SCREEN_W / 2 - tw / 2 - 30, 32, 30, a);
    ui_frame_rotated("cursor/pentspin", 0, SCREEN_W / 2 + tw / 2 + 30, 32, 30, -a);
    /* Las solapas, con LB y RB a los lados */
    const int w = tab_width();
    int x = (SCREEN_W - w * TAB_COUNT - 24) / 2;
    const uint8_t edge = COL(R_GRAY, 9), part = COL(R_GRAY, 3);
    pill(x - 44, 64, 30, 16, edge, part);
    text_centered_v(x - 29, 72, "LB", 1, COL(R_GRAY, 15));
    pill(x + w * TAB_COUNT + 38, 64, 30, 16, edge, part);
    text_centered_v(x + w * TAB_COUNT + 53, 72, "RB", 1, COL(R_GRAY, 15));
    for (int i = 0; i < TAB_COUNT; i++) {
        int t = k_tab_order[i], sel = t == s_tab;
        if (sel) {
            fb_blend_rect(x, 58, w, 28, COL(R_GOLD, 4), BLEND_50);
            frame_rect(x, 58, w, 28, COL(R_GOLD, 15));
        } else {
            frame_rect(x, 58, w, 28, COL(R_GRAY, 6));
        }
        int size = font_fit(k_tabs[t], 3, w - 12);
        font_draw_centered(x + w / 2, 72 - font_height(size) / 2, k_tabs[t], size, COL(R_GOLD, sel ? 15 : 11));
        x += w + 12;
    }
    if (s_tab == TAB_PAD)
        controls_draw_pad(0, SCREEN_W, input_mapping_default_style());
    else if (s_tab == TAB_KEYS)
        controls_draw_keys(&s_keyboard, 0, SCREEN_W);
    else
        draw_mapping();
    char hint[112];
    snprintf(hint, sizeof hint, "Left / right: switch tab    B: back");
    if (s_tab == TAB_PAD) {
        char mapping[64];
        snprintf(mapping, sizeof mapping, "RB - %s", tr("BUTTON MAPPING"));
        font_draw_centered(SCREEN_W / 2, 560, mapping, 2, COL(R_GOLD, 15));
    }
    if (!s_mapping_wait)
        font_draw_centered(SCREEN_W / 2, 580, hint, 2, COL(R_GOLD, 12));
}
