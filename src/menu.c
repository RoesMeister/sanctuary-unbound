#include "menu.h"

#include "audio.h"
#include "cinema.h"
#include "controls.h"
#include "font.h"
#include "game.h"
#include "map.h"
#include "ui.h"
#include "video.h"
#include "lang.h"
#include "net.h"
#include "fmt/fs.h"
#include "fmt/formats.h"

#include <SDL.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Menús con los gráficos del original:
   - Principal: el fondo de la expansión, el logo con fuego y los botones.
   - Elegir personaje: la pantalla de selección con las seis partidas.
   - Clase del personaje nuevo, y confirmar el borrado. */

static int s_stats_page;
enum { MS_MAIN, MS_STATS, MS_SLOTS, MS_CLASS, MS_NAME, MS_HARDCORE, MS_DELETE, MS_CINEMA, MS_DIFF, MS_CONTROLS, MS_LANG, MS_PLAY, MS_SEATS, MS_NET, MS_FIND,
       MS_LOBBY };
enum { MODE_STORY, MODE_ECO, MODE_NET_HOST, MODE_NET_JOIN };

/* Como el original: las cinemáticas entre jugar y salir (y los controles y el idioma). Uno o
   dos jugadores eligen después la historia o el Eco del Odio (docs/plan-eco-del-odio.md); la red
   local, cuántos juegan en esta máquina, crear o unirse y (al crear) la historia o el Eco */
enum { ITEM_ONE, ITEM_TWO, ITEM_NET, ITEM_CINEMA, ITEM_CONTROLS, ITEM_LANG, ITEM_QUIT };
static const char *const k_items[] = { "UN JUGADOR", "DOS JUGADORES", "RED LOCAL", "CINEMÁTICAS", "CONTROLES", "IDIOMA", "SALIR" };
#define NUM_ITEMS ((int)(sizeof k_items / sizeof k_items[0]))
enum { WIDE_MENU_TOP = 262, WIDE_MENU_ROW = 35, WIDE_MENU_WIDTH = 272 };
enum { CHARACTER_LIST_TOP = 98, CHARACTER_LIST_ROW = 83, CHARACTER_LIST_VISIBLE = 5 };
enum { SAVE_GRID_X = 34, SAVE_GRID_TOP = 78, SAVE_GRID_ROW = 184, SAVE_GRID_GAP = 8, SAVE_GRID_ROWS = 2 };

static int mouse_wide_choice(const InputState *in, int count, int *selection)
{
    int left = (SCREEN_W - WIDE_MENU_WIDTH) / 2;
    if (!in->mouse_pressed || in->mouse_x < left || in->mouse_x >= left + WIDE_MENU_WIDTH ||
        in->mouse_y < WIDE_MENU_TOP || in->mouse_y >= WIDE_MENU_TOP + count * WIDE_MENU_ROW)
        return 0;
    *selection = (in->mouse_y - WIDE_MENU_TOP) / WIDE_MENU_ROW;
    return 1;
}

/* Los menús que siguen, con los mismos botones (el último, VOLVER) */
static const char *const k_play_opts[] = { "HISTORIA", "ECO DEL ODIO", "VOLVER" };
static int net_device_limit(void)
{
    return SCREEN_W > SCREEN_BASE_W ? MAX_LOCAL : 2;
}

static const char *const k_net_opts[] = { "CREAR PARTIDA", "UNIRSE A UNA PARTIDA", "VOLVER" };
#define FIND_SHOWN 5 /* las partidas encontradas que entran como botones */

static int      s_state;
static int      s_sel;          /* botón del menú principal */
enum { CREATE_ROW = -1 };
static int      s_slot_sel = CREATE_ROW; /* Zero-based save index, or CREATE_ROW. */
static int      s_creation_slot;
static int      s_class_sel;
static int      s_creator = -1, s_name_key;
static int      s_name_grid;
static uint32_t s_class_selected_at;
static int      s_creation_light;
static int      s_creation_hardcore, s_join_hardcore;
static int      s_confirm_hardcore;
static char     s_creation_name[CHARACTER_NAME_MAX + 1];
/* Amazon, Assassin, Necromancer, Barbarian, Paladin, Sorceress, Warlock, Druid. */
static const int k_creation_order[] = { 1, 5, 4, 0, 3, 2, 7, 6 };
static int s_classic_lod, s_classic_scene;
static const char *const lod_base[] = {
        "frontend/amazon/am", "frontend/assassin/as", "frontend/necromancer/ne",
        "frontend/barbarian/ba", "frontend/paladin/pa", "frontend/sorceress/so", "frontend/druid/dz"
    };
static int lod_forward_fx(int i)
{
    /* The Amazon already carries her spear in all 54 body frames.
       The separate 44-frame trail is not synchronized to that sequence. */
    return i==2 || i==3 || i==4 || i==5;
}

static const int k_lod_order[] = {1,5,4,0,3,2,6};
static int creation_class(int place)
{
    return s_classic_lod ? k_lod_order[place] : k_creation_order[place];
}
enum { NAME_COLS = 6, NAME_ROWS = 5, NAME_ERASE = 28, NAME_DONE = 29 };
static const char k_name_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
static int      s_delete_sel;   /* 0 = sí, 1 = no */
static int      s_players;      /* 1 o 2 */
static int      s_picking;      /* qué jugador está eligiendo */
static int      s_slots[MAX_LOCAL], s_classes[MAX_LOCAL];
static char     s_seat_names[MAX_LOCAL][CHARACTER_NAME_MAX + 1];
static uint32_t s_ticks;
static uint32_t s_seat_chosen_at[MAX_LOCAL];
static SlotInfo s_info[SAVE_SLOTS];
static int      s_slot_rows[SAVE_SLOTS], s_slot_count;
static char     s_note[256];    /* aviso corto ("Ya la eligió el jugador 1") */
static int      s_note_ticks;
static int      s_movie_sel;    /* en el panel de cinemáticas (la última fila es "Cancelar") */
static int      s_diff_sel;     /* la dificultad elegida (0 Normal, 1 Pesadilla, 2 Infierno) */
static int      s_diff_max;     /* la más alta que tienen abierta todos los elegidos */
static int      s_terror = 1;   /* las zonas de terror (como la casilla de crear partida del Resurrected) */
static int      s_lang_sel;     /* en la lista de idiomas */
static int      s_mode;         /* MODE_*: la historia, el Eco del Odio, crear o unirse a una partida en red */
static int      s_net_sel;      /* en el panel de la red: 0 crear, 1 unirse */
static int      s_seat_limit, s_seats_joined, s_seat_cursor[MAX_LOCAL];
static char     s_net_found[8][64]; /* las partidas que contestaron */
static int      s_net_found_n, s_net_found_players[8], s_net_find_sel;
static int      s_net_found_mode[8];
#ifndef __EMSCRIPTEN__
static int s_ip_edit, s_ip_part, s_ip_value[4], s_ip_retry;
static char s_ip_target[16];
#endif
static char     s_net_ip[64];   /* a la que se une */
static int      s_net_diff;     /* la que elige el anfitrión */
static int      s_play_sel;     /* historia, Eco del Odio o volver */
static int      s_play_net;     /* ese menú es el de crear una partida en red */
static int      s_eco_game;     /* se juega el Eco del Odio (también en red: el que crea lo elige, el que se une lo ve) */

/* Con dos jugadores en esta máquina eligen los dos a la vez, cada uno con su joystick (o su lado del teclado: WASD,
   Espacio, Retroceso y Q; las flechas, Enter, Suprimir y M): su cursor en las partidas, la clase de una vacía en el
   mismo cuadro y LISTO. Cuando están los dos, se sigue. */
enum { PK_SLOT, PK_CLASS, PK_READY };
static struct {
    int sel;   /* la partida marcada (0..5) */
    int stage; /* PK_*: eligiendo partida, la clase de la nueva o listo */
    int cls;
} s_pk[MAX_LOCAL];
static int s_dual; /* la pantalla de las partidas es la de los dos a la vez */

/* Lo que dice cada clase (en la elección de la clase y en el cuadro de la partida nueva) */
static const char *const k_diffs[3] = { "NORMAL", "PESADILLA", "INFIERNO" };

static void read_slots(void)
{
    s_slot_count = 0;
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (game_slot_info(i + 1, &s_info[i]))
            s_slot_rows[s_slot_count++] = i;
}

static int slot_row_count(void)
{
    return s_slot_count + (!s_eco_game || !s_slot_count);
}

static int slot_at_row(int row)
{
    int create = !s_eco_game || !s_slot_count;
    return create && !row ? CREATE_ROW : s_slot_rows[row - create];
}

static int slot_row(int slot)
{
    for (int row = 0; row < slot_row_count(); row++)
        if (slot_at_row(row) == slot)
            return row;
    return 0;
}

static int move_slot(int slot, int direction)
{
    int n = slot_row_count();
    return slot_at_row((slot_row(slot) + direction + n) % n);
}

static int save_grid_enabled(void)
{
    return !s_dual && s_players == 1;
}

enum { SAVE_HINT_Y = 539 };

static const char *save_stats_hint(void)
{
    return tr("Up/Down: Browse   A: Select   X: Delete   Y: Stats   B: Back");
}

/* Measure the translated, remapped labels so only the Stats hint is clickable. */
static int save_stats_clicked(const InputState *in)
{
    if (!in->mouse_pressed || in->mouse_y < SAVE_HINT_Y - 6)
        return 0;
    const char *hint = save_stats_hint();
    int scale = font_fit(hint, 2, SCREEN_W - 48);
    const char *stats = strstr(hint, "Y:");
    const char *back = stats ? strstr(stats, "B:") : NULL;
    int right = SCREEN_W / 2 + (font_width(hint, scale) + 1) / 2;
    return stats && back && in->mouse_y < SAVE_HINT_Y + font_height(scale) + 6 &&
           in->mouse_x >= right - font_width(stats, scale) &&
           in->mouse_x < right - font_width(back, scale);
}

static int save_grid_columns(void)
{
    return SCREEN_W > SCREEN_BASE_W ? 6 : 3;
}

static int save_grid_width(void)
{
    int cols = save_grid_columns();
    return (SCREEN_W - 2 * SAVE_GRID_X - (cols - 1) * SAVE_GRID_GAP) / cols;
}

static int save_grid_first(void)
{
    int page_size = SAVE_GRID_ROWS * save_grid_columns();
    return slot_row(s_slot_sel) / page_size * page_size;
}

static int taken_by_other(int slot);

static int free_character_slot(int reserved)
{
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (i != reserved && !s_info[i].used && !s_info[i].damaged &&
            (s_dual || !taken_by_other(i + 1)))
            return i;
    return CREATE_ROW;
}

int menu_is_main(void)
{
    return s_state == MS_MAIN;
}

const char *menu_movie(void)
{
    return cinema_name(s_movie_sel);
}

/* Las imágenes del menú, en el hilo de trabajos mientras carga el juego */
void menu_preload(void)
{
    static const char *const k_images[] = {
        "frontend/gameselectscreenexp", "frontend/d2logoblackleft", "frontend/d2logoblackright",
        "frontend/d2logofireleft", "frontend/d2logofireright", "frontend/widebuttonblank", "cursor/pentspin",
        "frontend/cinematicsselectionexp",
    };
    for (unsigned k = 0; k < sizeof k_images / sizeof k_images[0]; k++)
        ui_preload(k_images[k]);
}

void menu_open(void)
{
    input_roster_reset();
    input_name_entry(0);
    input_mapping_clear_bindings();
    pal_load_menu();
    s_ticks = 0;
    game_stats_close();
    s_state = MS_MAIN;
    game_previews_changed();
    read_slots();
    audio_stop_all();     /* se callan los efectos y el ambiente de la partida */
    audio_environment(0);
    audio_music("music_options");
}

static void click(void)
{
    audio_play_name("cursor_button_click", AUDIO_NOPOS, AUDIO_NOPOS);
}

/* El personaje elegido da un paso al frente, con su sonido */
static void class_sound(int cls)
{
    char name[48];
    snprintf(name, sizeof name, "cursor_%s_select", game_class_voice(cls));
    audio_play_name(name, AUDIO_NOPOS, AUDIO_NOPOS);
}

int menu_players(void)
{
    return s_players;
}

const int *menu_slots(void)
{
    return s_slots;
}

const int *menu_classes(void)
{
    return s_classes;
}

int menu_difficulty(void)
{
    return s_diff_sel;
}

int menu_terror_zones(void)
{
    return s_terror;
}

const char *menu_language(void)
{
    return lang_code(s_lang_sel);
}

int menu_mode(void)
{
    if (s_eco_game)
        return NET_DISCOVERY_ECO;
    if (s_mode == MODE_NET_JOIN)
        return s_join_hardcore ? NET_MODE_HARDCORE : 0;
    return game_slot_hardcore(s_slots[0]) ? NET_MODE_HARDCORE : 0;
}

const char *menu_net_ip(void)
{
    return s_net_ip;
}

int menu_net_difficulty(void)
{
    return s_net_diff;
}

void menu_net_lobby(void)
{
    s_state = MS_LOBBY;
    s_net_diff = 0;
}

static void note(const char *text)
{
    snprintf(s_note, sizeof s_note, "%s", tr(text));
    s_note_ticks = 2 * 25;
}

void menu_net_failed(const char *why)
{
    note(why);
    s_note_ticks = 4 * 25;
    s_state = MS_NET;
}

/* Ya eligieron todos (s_slots y s_classes): la dificultad, la red o a jugar */
static MenuResult picks_done(void)
{
    if (s_mode == MODE_ECO) /* el Eco del Odio: la dificultad la da el nivel de los personajes */
        return MENU_START;
    if (s_mode == MODE_NET_HOST || s_mode == MODE_NET_JOIN) /* (la dificultad, en la sala de espera) */
        return s_mode == MODE_NET_HOST ? MENU_NET_HOST : MENU_NET_JOIN;
    /* La dificultad, si todos tienen abierta otra además de Normal (como el
       original: Pesadilla al vencer a Baal en Normal, Infierno en Pesadilla).
       Arranca en la más alta */
    s_diff_max = 2;
    for (int i = 0; i < s_players; i++) {
        const SlotInfo *info = s_slots[i] >= 1 && s_slots[i] <= SAVE_SLOTS ? &s_info[s_slots[i] - 1] : NULL;
        int m = info && info->used ? info->diff_max : 0;
        s_diff_max = m < s_diff_max ? m : s_diff_max;
    }
    s_diff_sel = s_diff_max;
    if (s_diff_max > 0) {
        s_state = MS_DIFF;
        return MENU_NONE;
    }
    return MENU_START;
}

/* The first selection sets the campaign mode. A guest follows its host. */
static int required_hardcore(int player)
{
    if (s_eco_game)
        return 0;
    if (s_mode == MODE_NET_JOIN)
        return s_join_hardcore;
    if (s_dual) {
        int other = 1 - player;
        if (s_pk[other].stage == PK_READY)
            return game_slot_hardcore(s_pk[other].sel + 1);
    } else {
        for (int i = 0; i < MAX_LOCAL; i++)
            if (i != player && s_slots[i] > 0)
                return game_slot_hardcore(s_slots[i]);
    }
    return -1;
}

static int hardcore_available(void)
{
    return required_hardcore(s_creator >= 0 ? s_creator : s_picking) < 0;
}

static int slot_blocked(int entry, int player)
{
    const SlotInfo *info = &s_info[entry];
    int required = required_hardcore(player);
    if (info->fallen)
        note("Fallen Hardcore character");
    else if (required >= 0 && info->hardcore != required)
        note(required ? "Hardcore characters only" : "Softcore characters only");
    else
        return 0;
    return 1;
}

static const char *slot_label(const SlotInfo *info,char *buf,size_t cap)
{
    game_display_name(buf,cap,info->name,info->cls,info->hardcore,info->honor);
    return buf;
}

static void fallen_record(const SlotInfo *info, char *line, size_t cap)
{
    int diff = info->death_diff >= 0 && info->death_diff < 3 ? info->death_diff : 0;
    snprintf(line, cap, tr("%s / Act %d / Kills %u / %u:%02u"), tr(k_diffs[diff]), info->death_act,
             info->kills, info->seconds / 3600, info->seconds / 60 % 60);
}

/* El jugador que estaba eligiendo ya tiene partida: sigue el otro o se arranca */
static MenuResult picked(int slot, int cls)
{
    s_slots[s_picking] = slot;
    s_classes[s_picking] = cls;
    if (s_seat_limit) {
        s_seat_chosen_at[s_picking] = s_ticks;
        const SlotInfo *info = &s_info[slot - 1];
        snprintf(s_seat_names[s_picking], sizeof s_seat_names[0], "%s",
                 info->used ? info->name : s_creation_name);
        input_roster_wait(s_seats_joined < s_seat_limit ? s_seats_joined : -1);
        s_state = MS_SEATS;
        return MENU_NONE;
    }
    if (s_picking + 1 < s_players) {
        s_picking++;
        input_roster_wait(s_picking);
        s_slot_sel = slot_at_row(0);
        s_state = MS_SLOTS;
        return MENU_NONE;
    }
    return picks_done();
}

static int creation_open(int creator, int reserved)
{
    if (s_eco_game) {
        note("Echo of Hatred requires an existing character.");
        return 0;
    }
    s_creation_slot = free_character_slot(reserved);
    if (s_creation_slot == CREATE_ROW) {
        note("No free character slots.");
        return 0;
    }
    s_creator = creator;
    s_creation_hardcore = required_hardcore(creator >= 0 ? creator : s_picking) == 1;
    s_classic_lod = fs_classic_lod();
    s_class_sel = s_name_key = 0;
    s_creation_name[0] = '\0';
    s_class_selected_at = s_ticks;
    s_classic_scene = s_classic_lod && fs_exists("data/global/ui/frontend/charactercreationscreenexp.dc6");
    if (s_classic_scene) {
        ui_preload("frontend/charactercreationscreenexp");
        ui_preload("frontend/fire");
        ui_preload("frontend/groundl");
        ui_preload("frontend/groundr");
        for (int i=0;i<7;i++) {
            char idle[48];
            snprintf(idle,sizeof idle,"%snu1",lod_base[i]);
            ui_preload(idle);
        }
    }
    if (s_classic_scene && pal_load_d2("fechar") != 0)
        s_classic_scene = 0;
    s_creation_light = s_classic_scene || pal_load_d2("act1") == 0;
    s_state = MS_CLASS;
    class_sound(creation_class(0));
    return 1;
}

/* Se entra a las partidas: con dos jugadores, un cursor para cada uno */
static void slots_enter(void)
{
    game_clear_creation_names();
    s_picking = 0;
    /* (con un joystick, o solo el teclado, como antes: de a uno, así un solo control elige por los dos;
       D2_DUAL_PICK=1 lo fuerza, para las pruebas) */
    memset(s_slots, 0, sizeof s_slots);
#ifdef D2_TOUCH
    /* LAN player count is local to this device. A touchscreen provides one
       player without a physical join button. Use the tap-enabled grid and
       the same automatic seat assignment as in single player. */
    if ((s_mode==MODE_NET_HOST || s_mode==MODE_NET_JOIN) && !input_num_pads())
        s_players=1;
#endif
    s_dual = s_players == 2 && getenv("D2_DUAL_PICK");
    s_seat_limit = !s_dual && s_players > 1 ? net_device_limit() : 0;
    if (s_seat_limit) {
        s_players = s_seats_joined = 1;
        memset(s_slots, 0, sizeof s_slots);
        s_seat_cursor[0] = slot_at_row(0);
    }
    if (!s_dual) {
        input_roster_begin();
        if (!s_seat_limit && s_players == 1)
            input_roster_auto_single();
    }
    s_slot_sel = slot_at_row(0);
    if (!s_seat_limit && s_players == 1 && (s_mode == MODE_STORY || s_mode == MODE_ECO)) {
        int last = game_last_solo_slot() - 1;
        if (last >= 0 && last < SAVE_SLOTS && s_info[last].used && !s_info[last].damaged &&
            !s_info[last].fallen && slot_at_row(slot_row(last)) == last)
            s_slot_sel = last;
    }
    s_pk[0].sel = s_pk[1].sel = s_slot_sel;
    s_pk[0].stage = s_pk[1].stage = PK_SLOT;
    s_state = s_seat_limit ? MS_SEATS : MS_SLOTS;
}

/* ¿Esa partida (0..5) ya la tomó el jugador k? (la eligió o está creando ahí su personaje) */
static int pk_taken(int k, int sel)
{
    return s_pk[k].stage != PK_SLOT && s_pk[k].sel == sel;
}

static void note_player(const char *fmt, int player)
{
    snprintf(s_note, sizeof s_note, tr(fmt), player);
    s_note_ticks = 2 * 25;
}

/* La pantalla de los dos a la vez: lo de cada jugador con lo suyo (in->player[k]) */
static MenuResult slots_dual_tick(const InputState *in)
{
    if (input_num_pads() < 2 && !getenv("D2_DUAL_PICK")) { /* (un joystick era el eco de otro, o se desconectó: de a uno) */
        s_dual = 0;
        s_picking = 0;
        s_slot_sel = slot_at_row(slot_row(s_pk[0].sel));
        return MENU_NONE;
    }
    for (int k = 0; k < 2; k++) {
        const PlayerInput *p = &in->player[k];
        int other = 1 - k, *sel = &s_pk[k].sel;
        switch (s_pk[k].stage) {
        case PK_SLOT:
            if (p->back) { /* (afuera, como con uno) */
                click();
                if (s_mode == MODE_NET_JOIN) {
                    net_discover_start();
                    s_state = MS_FIND;
                } else {
                    s_state = MS_PLAY;
                }
                return MENU_NONE;
            }
            if (p->nav_left || p->nav_up)
                *sel = move_slot(*sel, -1);
            if (p->nav_right || p->nav_down)
                *sel = move_slot(*sel, 1);
            if (p->drop && *sel != CREATE_ROW && !pk_taken(other, *sel)) {
                click();
                s_slot_sel = *sel;
                s_delete_sel = 1; /* arranca en "no", por las dudas */
                s_state = MS_DELETE;
                return MENU_NONE;
            }
            if (!p->action)
                break;
            if (*sel == CREATE_ROW) {
                if (creation_open(k, s_pk[other].stage == PK_READY ? s_pk[other].sel : CREATE_ROW)) {
                    s_pk[k].stage = PK_CLASS;
                    return MENU_NONE;
                }
            } else if (pk_taken(other, *sel)) {
                note_player("Ese personaje ya lo eligió el jugador %d", other + 1);
            } else if (!slot_blocked(*sel, k)) {
                class_sound(s_info[*sel].cls);
                s_pk[k].cls = s_info[*sel].cls;
                s_pk[k].stage = PK_READY;
            }
            break;
        default: /* listo: B lo deja elegir de nuevo */
            if (p->back) {
                click();
                if (*sel != CREATE_ROW && !s_info[*sel].used)
                    *sel = CREATE_ROW;
                s_pk[k].stage = PK_SLOT;
            }
            break;
        }
    }
    if (s_pk[0].stage != PK_READY || s_pk[1].stage != PK_READY)
        return MENU_NONE;
    for (int k = 0; k < 2; k++) {
        s_slots[k] = s_pk[k].sel + 1;
        s_classes[k] = s_pk[k].cls;
    }
    s_picking = 1;
    return picks_done();
}

static int taken_by_other(int slot)
{
    int count = s_seat_limit ? s_seats_joined : s_picking;
    for (int i = 0; i < count; i++)
        if (i != s_picking && s_slots[i] == slot)
            return 1;
    return 0;
}

static void leave_creation_scene(void)
{
    if (s_classic_scene) {
        ui_release_creation();
        pal_load_d2("act1");
        s_classic_scene = 0;
    }
    pal_load_menu();
}

static MenuResult finish_creation(void)
{
    int cls = creation_class(s_class_sel);
    game_set_creation_name(s_creation_slot + 1, s_creation_name);
    game_set_creation_hardcore(s_creation_slot + 1, s_creation_hardcore);
    leave_creation_scene();
    if (s_creator >= 0) {
        s_pk[s_creator].cls = cls;
        s_pk[s_creator].sel = s_creation_slot;
        s_pk[s_creator].stage = PK_READY;
        s_state = MS_SLOTS;
        return MENU_NONE;
    }
    return picked(s_creation_slot + 1, cls);
}

#define HC_TOP ((SCREEN_H - 260) / 2)
#define HC_CHOICE_Y (HC_TOP + 158)
#define HC_ROW 40

#ifdef D2_TOUCH
static int touch_margin(void)
{
    if (input_num_pads() || SCREEN_W <= 800 || s_state < MS_STATS || s_state > MS_DELETE) return 0;
    return SCREEN_W >= 1152 ? 176 : (SCREEN_W-800)/2;
}
static MenuResult menu_tick_inner(const InputState *in);
MenuResult menu_tick(const InputState *in)
{
    int margin=touch_margin();
    if (!margin) return menu_tick_inner(in);
    InputState local=*in;
    local.mouse_x-=margin;
    g_screen_width-=2*margin;
    clip_reset();
    MenuResult result=menu_tick_inner(&local);
    g_screen_width+=2*margin;
    clip_reset();
    return result;
}
static MenuResult menu_tick_inner(const InputState *in)
#else
MenuResult menu_tick(const InputState *in)
#endif
{
    s_ticks++;
    if (s_note_ticks > 0)
        s_note_ticks--;
    const InputState *raw = in;
    InputState selected_input;
    if (!s_dual && (s_state == MS_STATS || s_state == MS_SLOTS || s_state == MS_CLASS ||
                    s_state == MS_NAME || s_state == MS_HARDCORE || s_state == MS_DELETE)) {
        const PlayerInput *p = &in->player[s_picking];
        selected_input = (InputState){
            .menu_up = p->nav_up, .menu_down = p->nav_down,
            .menu_left = p->nav_left, .menu_right = p->nav_right,
            .menu_back = p->back, .menu_delete = p->drop,
            .confirm = p->action, .escape = in->escape
        };
        in = &selected_input;
    }
    int back = in->menu_back || in->escape;
    switch (s_state) {
    case MS_MAIN: {
        /* Steam desktop layouts send Escape for Back. Only Exit quits here. */
        if (in->escape)
            return MENU_NONE;
        if (in->menu_up)
            s_sel = (s_sel + NUM_ITEMS - 1) % NUM_ITEMS;
        if (in->menu_down)
            s_sel = (s_sel + 1) % NUM_ITEMS;
        if (mouse_wide_choice(raw, NUM_ITEMS, &s_sel) || in->confirm || in->start) {
            click();
            if (s_sel == ITEM_QUIT)
                return MENU_QUIT;
            if (s_sel == ITEM_CINEMA) {
                s_movie_sel = 0;
                s_state = MS_CINEMA;
                return MENU_NONE;
            }
            if (s_sel == ITEM_CONTROLS) {
                controls_open();
                s_state = MS_CONTROLS;
                return MENU_NONE;
            }
            if (s_sel == ITEM_LANG) {
                s_lang_sel = lang_current();
                s_state = MS_LANG;
                return MENU_NONE;
            }
            if (s_sel == ITEM_NET) {
#ifdef __EMSCRIPTEN__
                if (!getenv("D2_SERVIDOR")) { /* (el navegador no abre conexiones: pasan por d2port-servidor) */
                    note("Para la red local, abrí el juego con d2port-servidor");
                    return MENU_NONE;
                }
#endif
                s_net_sel = 0;
                s_state = MS_NET;
                return MENU_NONE;
            }
            s_players = s_sel == ITEM_TWO ? 2 : 1;
            s_play_net = 0;
            s_play_sel = 0;
            s_state = MS_PLAY;
        }
        return MENU_NONE;
    }

    case MS_PLAY: { /* la historia o el Eco del Odio */
        if (in->menu_up)
            s_play_sel = (s_play_sel + 2) % 3;
        if (in->menu_down)
            s_play_sel = (s_play_sel + 1) % 3;
        int accept = mouse_wide_choice(raw, 3, &s_play_sel) || in->confirm || in->start;
        if (back || (accept && s_play_sel == 2)) {
            click();
            s_state = s_play_net ? MS_NET : MS_MAIN;
            return MENU_NONE;
        }
        if (accept) {
            click();
            s_eco_game = s_play_sel == 1;
            s_mode = s_play_net ? MODE_NET_HOST : s_eco_game ? MODE_ECO : MODE_STORY;
            read_slots();
            slots_enter();
        }
        return MENU_NONE;
    }

    case MS_SEATS: {
        const PlayerInput *host = &in->player[0];
        if (in->escape || (host->back && !s_slots[0])) {
            click();
            input_roster_reset();
            if (s_mode == MODE_NET_JOIN) {
                net_discover_start();
                s_state = MS_FIND;
            } else {
                s_state = MS_PLAY;
            }
            return MENU_NONE;
        }
        if (s_seats_joined < s_seat_limit) {
            if (input_roster_ready(s_seats_joined)) {
                s_slots[s_seats_joined] = 0;
                s_seat_cursor[s_seats_joined++] = slot_at_row(0);
            }
        }
        int next_seat = 0;
        while (next_seat < s_seats_joined && input_roster_ready(next_seat))
            next_seat++;
        input_roster_wait(next_seat < s_seat_limit ? next_seat : -1);
        if (!input_roster_ready(0))
            return MENU_NONE;

        int all_ready = 1;
        for (int i = 0; i < s_seats_joined; i++)
            all_ready &= s_slots[i] != 0 && input_roster_ready(i);

        for (int i = 0; i < s_seats_joined; i++) {
            const PlayerInput *p = &in->player[i];
            if (p->back) {
                click();
                if (s_slots[i]) {
                    s_slots[i] = 0;
                } else if (i > 0) {
                    input_roster_remove(i);
                    s_seats_joined--;
                    for (int j = i; j < s_seats_joined; j++) {
                        s_slots[j] = s_slots[j + 1];
                        s_classes[j] = s_classes[j + 1];
                        s_seat_cursor[j] = s_seat_cursor[j + 1];
                        s_seat_chosen_at[j] = s_seat_chosen_at[j + 1];
                        memcpy(s_seat_names[j], s_seat_names[j + 1], sizeof s_seat_names[j]);
                    }
                    input_roster_wait(s_seats_joined);
                    return MENU_NONE;
                }
                continue;
            }

            int previous = p->nav_up || p->nav_left;
            int next = p->nav_down || p->nav_right;
            if (previous != next) {
                s_slots[i] = 0;
                s_seat_cursor[i] = move_slot(s_seat_cursor[i], next ? 1 : -1);
                click();
            }
            if (!p->action || s_slots[i])
                continue;
            s_picking = i;
            int selected = s_seat_cursor[i];
            if (selected == CREATE_ROW) {
                if (creation_open(-1, CREATE_ROW)) {
                    input_roster_wait(-1);
                    return MENU_NONE;
                }
            } else if (taken_by_other(selected + 1)) {
                for (int other = 0; other < s_seats_joined; other++)
                    if (s_slots[other] == selected + 1)
                        note_player("Ese personaje ya lo eligió el jugador %d", other + 1);
            } else if (!slot_blocked(selected, i)) {
                class_sound(s_info[selected].cls);
                picked(selected + 1, s_info[selected].cls);
            }
        }

        if (all_ready && s_slots[0] && (host->action || (in->local_pause_requests & 1u))) {
            for (int i = 0; i < s_seats_joined; i++)
                if (!s_slots[i])
                    return MENU_NONE;
            click();
            s_players = s_seats_joined;
            input_roster_wait(-1);
            return picks_done();
        }
        return MENU_NONE;
    }

    case MS_STATS:
        if (!back && (raw->player[s_picking].button[3] || raw->player[s_picking].stats_page ||
            (raw->mouse_pressed && raw->mouse_y>=536 && raw->mouse_y<564 &&
             raw->mouse_x>=40+(SCREEN_W-80)*2/3 && raw->mouse_x<SCREEN_W-40))) {
            click();
            note(game_stats_export()?"PNG saved to screenshots/profiles/":"Could not export PNG");
        } else if (game_stats_item_input(s_stats_page,in,raw,back)) {
            s_note_ticks=0;
            click();
        } else if (back || raw->mouse_pressed) {
            click();
            game_stats_close();
            s_state = MS_SLOTS;
        } else if (in->menu_left || in->menu_right || in->confirm) {
            click();
            s_stats_page = (s_stats_page + STATS_TABS + (in->menu_left ? -1 : 1)) % STATS_TABS;
        } else if (in->menu_up || in->menu_down || raw->mouse_wheel) {
            game_stats_scroll(s_stats_page,in->menu_up || raw->mouse_wheel > 0 ? -1 : 1);
        }
        return MENU_NONE;

    case MS_SLOTS: {
        if (s_dual)
            return slots_dual_tick(in);
        if (save_grid_enabled() && (in->menu_up || in->menu_down)) {
            int row = slot_row(s_slot_sel) + (in->menu_up ? -1 : 1) * save_grid_columns();
            if (row >= 0 && row < slot_row_count())
                s_slot_sel = slot_at_row(row);
        } else {
            if (in->menu_up || in->menu_left)
                s_slot_sel = move_slot(s_slot_sel, -1);
            if (in->menu_down || in->menu_right)
                s_slot_sel = move_slot(s_slot_sel, 1);
        }
        if (back) {
            click();
            if (s_picking > 0) {
                input_roster_release(s_picking);
                s_picking--;
                if (s_seat_limit)
                    s_state = MS_SEATS;
                else
                    input_roster_wait(s_picking);
                s_slot_sel = slot_at_row(0);
            } else {
                input_roster_reset();
                if (s_mode == MODE_NET_JOIN) {
                    net_discover_start();
                    s_state = MS_FIND;
                } else {
                    s_state = MS_PLAY;
                }
            }
            return MENU_NONE;
        }
        if (!input_roster_ready(s_picking))
            return MENU_NONE;
        if (in->menu_delete && s_slot_sel != CREATE_ROW && !taken_by_other(s_slot_sel + 1)) {
            click();
            s_delete_sel = 1; /* arranca en "no", por las dudas */
            s_state = MS_DELETE;
            return MENU_NONE;
        }
        int clicked = 0;
        if (save_grid_enabled() && raw->mouse_pressed) {
            int x = raw->mouse_x - SAVE_GRID_X, y = raw->mouse_y - SAVE_GRID_TOP;
            int width = save_grid_width(), stride = width + SAVE_GRID_GAP;
            int col = x / stride, cols = save_grid_columns();
            if (x >= 0 && col < cols && x % stride < width && y >= 0 &&
                y < SAVE_GRID_ROWS * SAVE_GRID_ROW && y % SAVE_GRID_ROW < SAVE_GRID_ROW - SAVE_GRID_GAP) {
                int entry = save_grid_first() + y / SAVE_GRID_ROW * cols + col;
                if (entry < slot_row_count()) {
                    s_slot_sel = slot_at_row(entry);
                    clicked = 1;
                }
            }
        } else if (s_picking == 0 && raw->mouse_pressed && raw->mouse_x >= 34 && raw->mouse_x < SCREEN_W - 34 &&
            raw->mouse_y >= CHARACTER_LIST_TOP && raw->mouse_y < CHARACTER_LIST_TOP + CHARACTER_LIST_VISIBLE * CHARACTER_LIST_ROW) {
            int selected = slot_row(s_slot_sel);
            int first = selected >= CHARACTER_LIST_VISIBLE ? selected - CHARACTER_LIST_VISIBLE + 1 : 0;
            int row = first + (raw->mouse_y - CHARACTER_LIST_TOP) / CHARACTER_LIST_ROW;
            if (row < slot_row_count()) {
                s_slot_sel = slot_at_row(row);
                clicked = 1;
            }
        }
        if (save_grid_enabled() && s_slot_sel != CREATE_ROW &&
            (raw->player[s_picking].button[3] || raw->player[s_picking].stats_page ||
             save_stats_clicked(raw) ||
             (s_info[s_slot_sel].fallen && (clicked || in->confirm || in->start)))) {
            if (game_stats_open(s_slot_sel + 1)) {
                click();
                s_note_ticks=0;
                s_stats_page = STATS_CHARACTER;
                s_state = MS_STATS;
            } else note("Damaged save");
            return MENU_NONE;
        }
        if (clicked || in->confirm || in->start) {
            if (s_slot_sel == CREATE_ROW) {
                creation_open(-1, s_picking > 0 ? s_slots[0] - 1 : CREATE_ROW);
                return MENU_NONE;
            }
            if (taken_by_other(s_slot_sel + 1)) {
                note("Ese personaje ya lo eligió el jugador 1");
                return MENU_NONE;
            }
            if (slot_blocked(s_slot_sel, s_picking))
                return MENU_NONE;
            const SlotInfo *info = &s_info[s_slot_sel];
            class_sound(info->cls);
            return picked(s_slot_sel + 1, info->cls);
        }
        return MENU_NONE;
    }

    case MS_HARDCORE:
    case MS_CLASS:
    case MS_NAME: {
        const PlayerInput *p = s_creator >= 0 ? &in->player[s_creator] : NULL;
        int dx = p ? p->nav_right - p->nav_left : in->menu_right - in->menu_left;
        int dy = p ? p->nav_down - p->nav_up : in->menu_down - in->menu_up;
        int accept = p ? p->action : in->confirm;
        if (s_state == MS_HARDCORE) {
            int cancel = in->escape || (p ? p->back : back);
            if (raw->mouse_pressed) {
                int y = raw->mouse_y - HC_CHOICE_Y;
                if (abs(raw->mouse_x - SCREEN_W / 2) > 160 || y < 0 || y >= 2 * HC_ROW)
                    return MENU_NONE;
                s_confirm_hardcore = y / HC_ROW;
                accept = 1;
            } else if (!cancel && (dx || dy)) {
                s_confirm_hardcore ^= 1;
                click();
                return MENU_NONE;
            }
            if (!cancel && !accept)
                return MENU_NONE;
            click();
            if (!cancel && s_confirm_hardcore)
                return finish_creation();
            s_state = MS_CLASS;
            return MENU_NONE;
        }
        if (in->escape || (p ? p->back : back)) {
            click();
            if (s_state == MS_NAME) {
                input_name_entry(0);
                s_state = MS_CLASS;
            } else {
                if (s_creator >= 0)
                    s_pk[s_creator].stage = PK_SLOT;
                s_state = s_seat_limit ? MS_SEATS : MS_SLOTS;
                leave_creation_scene();
            }
            return MENU_NONE;
        }
        if (s_state == MS_CLASS) {
            if (hardcore_available() && (dy || (raw->mouse_pressed &&
                raw->mouse_x >= SCREEN_W / 2 - 200 && raw->mouse_x <= SCREEN_W / 2 + 200 &&
                raw->mouse_y >= SCREEN_H - 80 && raw->mouse_y < SCREEN_H - 48))) {
                s_creation_hardcore = !s_creation_hardcore;
                click();
            }
            if (dx) {
                int count = s_classic_lod ? 7 : NUM_CLASSES;
                s_class_sel = (s_class_sel + count + dx) % count;
                s_class_selected_at = s_ticks;
                class_sound(creation_class(s_class_sel));
            }
            if (accept) {
                click();
                s_state = MS_NAME;
                s_name_grid = !s_creation_name[0];
                input_name_entry(1);
            }
            return MENU_NONE;
        }
        /* Steam may send both a D-pad event and the corresponding arrow. */
        if (!dx) dx = raw->name_dx;
        if (!dy) dy = raw->name_dy;
        if (dx || dy) s_name_grid = 1;
        int col = (s_name_key % NAME_COLS + NAME_COLS + dx) % NAME_COLS;
        int row = (s_name_key / NAME_COLS + NAME_ROWS + dy) % NAME_ROWS;
        s_name_key = row * NAME_COLS + col;
        {
            size_t len = strlen(s_creation_name);
            if (raw->name_erase && len)
                s_creation_name[--len] = 0;
            for (const char *c = raw->name_text; *c && len < CHARACTER_NAME_MAX; c++) {
                int letter = (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z');
                if (letter || (len && (*c == '-' || *c == '_')))
                    s_creation_name[len++] = *c;
            }
            s_creation_name[len] = 0;
            if (raw->name_text[0] || raw->name_erase)
                s_name_grid = !len;
            if (raw->name_click) {
                int key_w = (SCREEN_W - 2 * 128 - 36) / NAME_COLS;
                int x = raw->mouse_x - (128 + 18), y = raw->mouse_y - (110 + 106);
                if (x >= 0 && y >= 0 && x < NAME_COLS * key_w && y < NAME_ROWS * 43 &&
                    x % key_w < key_w - 3 && y % 43 < 38) {
                    s_name_key = (y / 43) * NAME_COLS + x / key_w;
                    accept = 1;
                }
            }
            if (raw->name_accept && !accept) {
                if (!s_name_grid) s_name_key = NAME_DONE;
                accept = 1;
            }
        }
        if (accept) {
            click();
            size_t len = strlen(s_creation_name);
            if (s_name_key < NAME_ERASE && len < CHARACTER_NAME_MAX && (len || s_name_key < 26)) {
                char ch = k_name_letters[s_name_key];
                s_creation_name[len] = len && ch >= 'A' && ch <= 'Z' ? (char)(ch + 'a' - 'A') : ch;
                s_creation_name[len + 1] = '\0';
            } else if (s_name_key == NAME_ERASE && len) {
                s_creation_name[len - 1] = '\0';
            } else if (s_name_key == NAME_DONE && len >= 2) {
                input_name_entry(0);
                if (s_creation_hardcore) {
                    s_confirm_hardcore = 0;
                    s_state = MS_HARDCORE;
                    return MENU_NONE;
                }
                return finish_creation();
            }
        }
        return MENU_NONE;
    }

    case MS_CINEMA: {
        /* Las que no se vieron todavía no se pueden elegir (las saltea) */
        int n = cinema_count() + 1, step = in->menu_up ? -1 : in->menu_down ? 1 : 0;
        for (int k = 0; step && k < n; k++) {
            s_movie_sel = (s_movie_sel + step + n) % n;
            if (s_movie_sel == n - 1 || cinema_seen(s_movie_sel))
                break;
        }
        if (back || ((in->confirm || in->start) && s_movie_sel == n - 1)) {
            click();
            s_state = MS_MAIN;
            return MENU_NONE;
        }
        if ((in->confirm || in->start) && cinema_seen(s_movie_sel)) {
            click();
            return MENU_MOVIE;
        }
        return MENU_NONE;
    }

    case MS_CONTROLS:
        if (!controls_tick(in))
            s_state = MS_MAIN;
        return MENU_NONE;

    case MS_NET: /* la red local: crear la partida (después, la historia o el Eco) o unirse a una */
        if (in->menu_up)
            s_net_sel = (s_net_sel + 2) % 3;
        if (in->menu_down)
            s_net_sel = (s_net_sel + 1) % 3;
        if (back || ((in->confirm || in->start) && s_net_sel == 2)) {
            click();
            s_state = MS_MAIN;
            return MENU_NONE;
        }
        if (in->confirm || in->start) {
            click();
            s_players = 2;
            s_picking = 0;
            read_slots();
            if (s_net_sel == 0) {
                s_play_net = 1;
                s_play_sel = 0;
                s_state = MS_PLAY;
            } else {
                s_mode = MODE_NET_JOIN;
                s_net_found_n = s_net_find_sel = 0;
#ifndef __EMSCRIPTEN__
                s_ip_edit = s_ip_retry = 0;
                s_ip_target[0] = 0;
#endif
                net_discover_start();
                s_state = MS_FIND;
            }
        }
        return MENU_NONE;

    case MS_FIND: { /* las partidas de la red local (se pregunta cada dos segundos), y el botón de volver */
        if (s_ticks % 50 == 0)
            net_discover_start();
        s_net_found_n = net_discover_poll(s_net_found, s_net_found_players, s_net_found_mode, FIND_SHOWN);
#ifndef __EMSCRIPTEN__
        if (s_net_found_n) {
            if (s_ip_edit || s_ip_retry) s_net_find_sel = 0;
            s_ip_edit = s_ip_retry = 0;
        } else if (s_ip_edit) {
            if (back) {
                s_ip_edit = 0;
                return MENU_NONE;
            }
            s_ip_part = (s_ip_part + 4 + !!in->menu_right - !!in->menu_left) % 4;
            int *value = &s_ip_value[s_ip_part];
            *value = (*value + 256 + !!in->menu_up - !!in->menu_down) % 256;
            if (in->confirm || in->start) {
                snprintf(s_ip_target,sizeof s_ip_target,"%d.%d.%d.%d",
                         s_ip_value[0],s_ip_value[1],s_ip_value[2],s_ip_value[3]);
                net_discover_ip(s_ip_target);
                s_ip_edit = 0;
                s_ip_retry = 75;
            }
            return MENU_NONE;
        } else {
            if (s_ip_retry && --s_ip_retry && s_ip_retry % 25 == 0) net_discover_ip(s_ip_target);
            if (in->menu_up || in->menu_down) s_net_find_sel = !s_net_find_sel;
            if (back || ((in->confirm || in->start) && s_net_find_sel)) {
                net_discover_stop();
                s_state = MS_NET;
                s_ip_retry = s_net_find_sel = 0;
            } else if (in->confirm || in->start) {
                if (!*s_ip_target) {
                    if (sscanf(net_my_ip(),"%d.%d.%d.%d",&s_ip_value[0],&s_ip_value[1],
                               &s_ip_value[2],&s_ip_value[3]) != 4) {
                        s_ip_value[0]=192; s_ip_value[1]=168; s_ip_value[2]=1; s_ip_value[3]=1;
                    }
                }
                s_ip_edit = 1;
                s_ip_retry = 0;
                s_ip_part = 3;
            }
            return MENU_NONE;
        }
#endif
        int n = s_net_found_n + 1; /* (el último: volver) */
        if (s_net_find_sel >= n)
            s_net_find_sel = n - 1;
        if (in->menu_up)
            s_net_find_sel = (s_net_find_sel + n - 1) % n;
        if (in->menu_down)
            s_net_find_sel = (s_net_find_sel + 1) % n;
        if (back || ((in->confirm || in->start) && s_net_find_sel == n - 1)) {
            click();
            net_discover_stop();
            s_state = MS_NET;
            return MENU_NONE;
        }
        if (in->confirm || in->start) {
            click();
            if ((s_net_found_mode[s_net_find_sel] & (NET_DISCOVERY_RUNNING|NET_DISCOVERY_JOINABLE)) == NET_DISCOVERY_RUNNING)
                return MENU_NONE;
            snprintf(s_net_ip, sizeof s_net_ip, "%s", s_net_found[s_net_find_sel]);
            s_eco_game = (s_net_found_mode[s_net_find_sel] & NET_DISCOVERY_ECO) != 0;
            s_join_hardcore = (s_net_found_mode[s_net_find_sel] & NET_MODE_HARDCORE) != 0;
            net_discover_stop();
            s_players = 2;
            slots_enter();
        }
        return MENU_NONE;
    }

    case MS_LOBBY: { /* la sala de espera: los que se unieron; el anfitrión elige la dificultad y empieza */
        const PlayerInput *leader = &in->player[0];
        net_poll();
        if (net_error()) {
            note(net_error());
            s_note_ticks = 4 * 25;
            net_close();
            s_state = MS_NET;
            return MENU_NONE;
        }
        if (net_started())
            return MENU_NET_START;
        int cls[MAX_PLAYERS], lvl[MAX_PLAYERS], own[MAX_PLAYERS], dmax[MAX_PLAYERS];
        int n = net_lobby(cls, lvl, own, dmax, MAX_PLAYERS), top = 2;
        for (int i = 0; i < n; i++)
            top = dmax[i] < top ? dmax[i] : top;
        if (s_net_diff > top)
            s_net_diff = top;
        if (net_role() == NET_HOST && (leader->nav_left || leader->nav_right) && top > 0 && !s_eco_game) {
            click();
            s_net_diff = (s_net_diff + (leader->nav_right ? 1 : top)) % (top + 1);
        }
        if (in->escape || leader->back) {
            click();
            net_close();
            s_state = MS_NET;
            return MENU_NONE;
        }
        if (net_role() == NET_HOST && (leader->action || (in->local_pause_requests & 1u))) {
            click();
            return MENU_NET_GO;
        }
        return MENU_NONE;
    }

    case MS_LANG: /* otro idioma: el juego vuelve a arrancar en ese (main.c) */
        if (in->menu_up)
            s_lang_sel = (s_lang_sel + LANG_COUNT - 1) % LANG_COUNT;
        if (in->menu_down)
            s_lang_sel = (s_lang_sel + 1) % LANG_COUNT;
        if (back) {
            click();
            s_state = MS_MAIN;
            return MENU_NONE;
        }
        if (in->confirm || in->start) {
            click();
            s_state = MS_MAIN;
            return s_lang_sel == lang_current() ? MENU_NONE : MENU_RESTART;
        }
        return MENU_NONE;

    case MS_DIFF: {
        if (in->menu_up)
            s_diff_sel = (s_diff_sel + s_diff_max) % (s_diff_max + 1);
        if (in->menu_down)
            s_diff_sel = (s_diff_sel + 1) % (s_diff_max + 1);
        if (in->menu_left || in->menu_right) {
            click();
            s_terror = !s_terror;
        }
        if (back) {
            click();
            s_state = s_seat_limit ? MS_SEATS : MS_SLOTS;
            if (s_seat_limit && s_seats_joined < s_seat_limit)
                input_roster_wait(s_seats_joined);
            s_pk[0].stage = s_pk[1].stage = PK_SLOT; /* (con los dos a la vez: eligen de nuevo) */
            s_slot_sel = s_pk[0].sel = s_pk[1].sel = slot_at_row(0);
            return MENU_NONE;
        }
        int clicked = 0;
        if (raw->mouse_pressed && raw->mouse_x >= 150 && raw->mouse_x < 484 && raw->mouse_y >= 240) {
            int difficulty = (raw->mouse_y - 240) / 34;
            if (difficulty <= s_diff_max) {
                s_diff_sel = difficulty;
                clicked = 1;
            }
        }
        if (clicked || in->confirm || in->start) {
            click();
            return MENU_START;
        }
        return MENU_NONE;
    }

    case MS_DELETE:
        if (in->menu_up || in->menu_down || in->menu_left || in->menu_right)
            s_delete_sel ^= 1;
        if (back) {
            click();
            s_state = MS_SLOTS;
            return MENU_NONE;
        }
        if (in->confirm || in->start) {
            click();
            if (s_delete_sel == 0) {
                game_delete_slot(s_slot_sel + 1);
                read_slots();
                if (!s_info[s_slot_sel].used) {
                    for (int k = 0; k < 2; k++)
                        if (s_pk[k].sel == s_slot_sel)
                            s_pk[k].sel = slot_at_row(0);
                    s_slot_sel = slot_at_row(0);
                }
            }
            s_state = MS_SLOTS;
        }
        return MENU_NONE;
    }
    return MENU_NONE;
}

/* ---- Dibujo ---- */

/* Los pentagramas a los lados de lo elegido: el de frente (cuadro 0 de
   pentspin), plano, girando sobre sí mismo. Centrados en la altura `cy` y
   a la misma distancia del texto (de ancho text_w, centrado en cx). */
static void draw_pentagrams(int cx, int cy, int text_w, int size)
{
    float a = (float)SDL_GetTicks() * 0.0015f; /* una vuelta cada 4 segundos */
    int gap = text_w / 2 + size / 2 + 12;
    ui_frame_rotated("cursor/pentspin", 0, cx - gap, cy, size, a);
    ui_frame_rotated("cursor/pentspin", 0, cx + gap, cy, size, -a);
}

/* Botón ancho del menú original (dos pedazos: 256 + 16) con el texto encima */
static void draw_wide_button(int x, int y, const char *text, int selected)
{
    ui_frame("frontend/widebuttonblank", selected ? 2 : 0, x, y);
    ui_frame("frontend/widebuttonblank", selected ? 3 : 1, x + 256, y);
    int f = font_fit(text, FONT_EXOCET_ENGRAVED, 236), w = font_width(text, f); /* (entre los pentagramas) */
    font_draw_centered(x + 136, y + (35 - font_height(f)) / 2 + 1, text, f,
                       COL(R_GRAY, 5)); /* grabado en la piedra; lo elegido lo marcan los pentagramas */
    if (selected) /* el botón mide 272 x 35: en el medio de la altura */
        draw_pentagrams(x + 136, y + 18, w, 26);
}

static void draw_menu_background(void)
{
    const char *path = "frontend/gameselectscreenexp";
    if (SCREEN_W == SCREEN_BASE_W) {
        ui_grid(path, 0, 12, 4, 0, 0);
        return;
    }

    /* Scale just the backdrop. Anchor its painted subtitle so it stays
       between the separately drawn logo and buttons. */
    const int subtitle_y = 205;
    int offset_y = subtitle_y - subtitle_y * SCREEN_W / SCREEN_BASE_W;
    for (int row = 0, y = 0; row < 3; row++) {
        int row_height = 0;
        for (int col = 0, x = 0; col < 4; col++) {
            int frame = row * 4 + col, w, h;
            if (!ui_frame_size(path, frame, &w, &h))
                return;
            int x0 = x * SCREEN_W / SCREEN_BASE_W, x1 = (x + w) * SCREEN_W / SCREEN_BASE_W;
            int y0 = y * SCREEN_W / SCREEN_BASE_W, y1 = (y + h) * SCREEN_W / SCREEN_BASE_W;
            ui_frame_scaled(path, frame, x0, offset_y + y0, x1 - x0, y1 - y0, -1);
            x += w;
            if (h > row_height)
                row_height = h;
        }
        y += row_height;
    }
}

static void draw_logo(void)
{
    /* La mitad negra y el fuego de cada lado, animados como en el original */
    int f = (int)(s_ticks / 2) % 30;
    ui_frame_anchor("frontend/d2logoblackleft", f, SCREEN_W / 2, 120, BLEND_75);
    ui_frame_anchor("frontend/d2logoblackright", f, SCREEN_W / 2, 120, BLEND_75);
    ui_frame_anchor("frontend/d2logofireleft", f, SCREEN_W / 2, 120, BLEND_ADD);
    ui_frame_anchor("frontend/d2logofireright", f, SCREEN_W / 2, 120, BLEND_ADD);
}

static void language_menu_label(char *label, size_t size)
{
    const char *local = tr(k_items[ITEM_LANG]);
    snprintf(label, size, "%s%s", local, lang_en() ? "" : " / LANGUAGE");
}

static void draw_main(void)
{
    draw_menu_background();
    draw_logo();
    char language[96];
    language_menu_label(language, sizeof language);
    for (int i = 0; i < NUM_ITEMS; i++)
        draw_wide_button((SCREEN_W - WIDE_MENU_WIDTH) / 2, WIDE_MENU_TOP + i * WIDE_MENU_ROW,
                         i == ITEM_LANG ? language : i == ITEM_TWO && SCREEN_W > SCREEN_BASE_W ?
                         "LOCAL CO-OP" : k_items[i], i == s_sel);

    char buf[64];
    snprintf(buf, sizeof buf, tr("Joysticks conectados: %d"), input_num_pads());
    font_draw_centered(SCREEN_W / 2, SCREEN_H - 50, buf, 2, COL(R_GRAY, 13));
#ifdef D2_VERSION
    /* Edition names identify the loaded data, independently of graphics settings. */
    snprintf(buf, sizeof buf, "%s - %s", D2_VERSION,
             fs_classic_lod() ? tr("Classic edition label") : tr("Resurrected"));
    font_draw(SCREEN_W - 18 - font_width(buf, 1), SCREEN_H - 24, buf, 1, COL(R_GRAY, 11));
#endif
    if (s_note_ticks > 0) /* (en el navegador: la red local) */
        font_draw_centered(SCREEN_W / 2, SCREEN_H - 72, s_note, font_fit(s_note, 2, 600), COL(R_RED, 13));
}

static void draw_select_outline(int x, int y, int w, int h);
static void draw_save_grid(void);

static void draw_character_list(int x, int width, int slot, int player)
{
    enum { VISIBLE = CHARACTER_LIST_VISIBLE, TOP = CHARACTER_LIST_TOP, ROW_H = CHARACTER_LIST_ROW };
    int count = slot_row_count(), selected = slot_row(slot);
    int first = selected >= VISIBLE ? selected - VISIBLE + 1 : 0;
    uint8_t white = COL(R_GRAY, 15), gold = COL(R_GOLD, 15);
    if (player >= 0) {
        char label[32];
        snprintf(label, sizeof label, "PLAYER %d%s", player + 1, s_pk[player].stage == PK_READY ? " - READY" : "");
        font_draw_centered(x + width / 2, TOP - 23, label, 2, white);
    }
    for (int row = first; row < count && row < first + VISIBLE; row++) {
        int entry = slot_at_row(row), y = TOP + (row - first) * ROW_H;
        ui_dark_box(x, y, width, ROW_H - 5);
        if (row == selected)
            draw_select_outline(x, y, width, ROW_H - 5);
        if (entry == CREATE_ROW) {
            const char *label = s_eco_game ? "NO CHARACTERS AVAILABLE" : "CREATE NEW CHARACTER";
            font_draw(x + 24, y + 25, label, font_fit(label, 3, width - 48), s_eco_game ? white : gold);
            continue;
        }
        const SlotInfo *info = &s_info[entry];
        char name[128]; game_display_name(name,sizeof name,info->name,info->cls,info->hardcore,info->honor);
        int taken = player >= 0 ? pk_taken(1 - player, entry) : taken_by_other(entry + 1);
        uint8_t muted = COL(R_STONE, 10);
        game_draw_slot_hero(entry + 1, x + 47, y + 76, (int)s_ticks / 2);
        font_draw(x + 92, y + 10, name, font_fit(name, 3, width - 120), taken ? muted : gold);
        char line[96];
        snprintf(line, sizeof line, "Level %d  %s", info->level, game_class_name(info->cls));
        font_draw(x + 92, y + 38, line, font_fit(line, 2, width - 110), taken ? muted : white);
        if (info->fallen) {
            fallen_record(info, line, sizeof line);
            font_draw(x + 92, y + 58, line, font_fit(line, 2, width - 110), COL(R_RED, 14));
        } else if (info->hardcore) {
            font_draw(x + 92, y + 58, tr("Hardcore"), 1, COL(R_RED, 14));
        } else if (taken || s_eco_game) {
            if (taken)
                snprintf(line, sizeof line, "Selected by the other player");
            else
                snprintf(line, sizeof line, "Best wave: %d", info->eco_best);
            font_draw(x + 92, y + 58, line, 1, muted);
        }
    }
    if (count > VISIBLE) {
        char position[40];
        snprintf(position, sizeof position, "%d / %d", selected + 1, count);
        font_draw_centered(x + width / 2, 520, position, 2, white);
    }
}

static void draw_slots(void)
{
    draw_menu_background();
    int grid = save_grid_enabled();
    int panel_height = grid ? 501 : 521;
    ui_dark_box(20, 24, SCREEN_W - 40, panel_height);
    draw_select_outline(20, 24, SCREEN_W - 40, panel_height);
    char title[64];
    if (!s_dual && !input_roster_ready(s_picking)) {
        snprintf(title, sizeof title, tr("PLAYER %d - PRESS A BUTTON TO JOIN"), s_picking + 1);
        font_draw_centered(SCREEN_W / 2, 222, title, font_fit(title, FONT_EXOCET, SCREEN_W - 80), COL(R_GOLD, 15));
        if (s_picking == 0)
            font_draw_centered(SCREEN_W / 2, 274, tr("Enter: Keyboard & Mouse"), 2, COL(R_GRAY, 15));
        return;
    }
    if (!s_dual)
        snprintf(title, sizeof title, tr("PLAYER %d - CHOOSE CHARACTER"), s_picking + 1);
    else
        snprintf(title, sizeof title, "%s", s_eco_game ? "ECHO OF HATRED" : "CHOOSE CHARACTER");
    font_draw_centered(SCREEN_W / 2, 42, title, FONT_EXOCET, COL(R_GOLD, 15));
    if (s_dual) {
        draw_character_list(34, SCREEN_W / 2 - 43, s_pk[0].sel, 0);
        draw_character_list(SCREEN_W / 2 + 9, SCREEN_W / 2 - 43, s_pk[1].sel, 1);
    } else if (grid) {
        draw_save_grid();
    } else {
        draw_character_list(34, SCREEN_W - 68, s_slot_sel, -1);
    }
    if (grid) {
        const char *hint = s_slot_sel == CREATE_ROW
            ? tr("Up / Down: Browse     A: Select     X: Delete     B: Back")
            : save_stats_hint();
        font_draw_centered(SCREEN_W / 2, SAVE_HINT_Y, hint, font_fit(hint, 2, SCREEN_W - 48), COL(R_GRAY, 15));
    } else {
        font_draw_centered(SCREEN_W / 2, 555, "Up / Down: Browse     A: Select     X: Delete     B: Back",
                           2, COL(R_GRAY, 15));
    }
    char record[96];
    const char *footer = s_note_ticks > 0 ? s_note : NULL;
    if (grid && s_slot_sel != CREATE_ROW && s_info[s_slot_sel].fallen) {
        fallen_record(&s_info[s_slot_sel], record, sizeof record);
        footer = record;
    }
    if (footer) {
        int note_y = grid ? 471 : 511;
        ui_dark_box(56, note_y, SCREEN_W - 112, 31);
        font_draw_centered(SCREEN_W / 2, note_y + 8, footer, font_fit(footer, 2, SCREEN_W - 132), COL(R_RED, 13));
    }
}
/* Contorno del personaje elegido: doble línea dorada con las esquinas
   remarcadas (sin rellenar: se ve el personaje adentro) */
static void draw_select_outline(int x, int y, int w, int h)
{
    uint8_t outer = COL(R_GOLD, 15), inner = COL(R_GOLD, 8);
    fb_fill_rect(x, y, w, 1, outer);
    fb_fill_rect(x, y + h - 1, w, 1, outer);
    fb_fill_rect(x, y, 1, h, outer);
    fb_fill_rect(x + w - 1, y, 1, h, outer);
    fb_fill_rect(x + 2, y + 2, w - 4, 1, inner);
    fb_fill_rect(x + 2, y + h - 3, w - 4, 1, inner);
    fb_fill_rect(x + 2, y + 2, 1, h - 4, inner);
    fb_fill_rect(x + w - 3, y + 2, 1, h - 4, inner);
    const int c = 12; /* las esquinas, más gruesas */
    for (int k = 0; k < 2; k++) {
        int cx = k ? x + w - c : x;
        fb_fill_rect(cx, y, c, 3, outer);
        fb_fill_rect(cx, y + h - 3, c, 3, outer);
    }
    fb_fill_rect(x, y, 3, c, outer);
    fb_fill_rect(x + w - 3, y, 3, c, outer);
    fb_fill_rect(x, y + h - c, 3, c, outer);
    fb_fill_rect(x + w - 3, y + h - c, 3, c, outer);
}

static int creation_load_tiles(const char *path, Dt1 *tiles)
{
    size_t size;
    uint8_t *raw = fs_read(path, &size);
    if (raw && dt1_load_lazy(raw, size, tiles) == 0)
        return 1;
    free(raw);
    return 0;
}

static const Dt1Tile *creation_tile(const Dt1 *tiles, int orientation, int style, int sequence)
{
    for (int i = 0; i < tiles->num_tiles; i++) {
        const Dt1Tile *t = &tiles->tiles[i];
        if (t->orientation == orientation && t->main_index == style && t->sub_index == sequence) {
            t = dt1_tile_ready(t);
            if (t->pixels)
                return t;
        }
    }
    return NULL;
}

static void draw_creation_ground(int fire_x, int fire_y)
{
    enum { ROWS = 17, COLS = 13, TOP = -12, LEFT = -6 };
    static int loaded;
    static Dt1 tiles, camp_props;
    static const Dt1Tile *ground[ROWS][COLS];
    if (!loaded) {
        size_t size;
        Ds1 camp = { 0 };
        uint8_t *raw = fs_read("data/global/tiles/act1/town/towne1.ds1", &size);
        if (raw)
            ds1_load(raw, size, &camp);
        free(raw);
        creation_load_tiles("data/global/tiles/act1/town/floor.dt1", &tiles);
        creation_load_tiles("data/global/tiles/act1/town/objects.dt1", &camp_props);
        const Dt1Tile *grass = creation_tile(&tiles, ORI_FLOOR, 0, 0);
        /* Ground from the east town preset, centered on its bonfire at subtile (157, 82). */
        for (int row = 0; row < ROWS; row++)
            for (int col = 0; col < COLS; col++) {
                int diagonal = row + TOP, across = 2 * (col + LEFT) + (diagonal & 1);
                int tx = 31 + (diagonal + across) / 2, ty = 16 + (diagonal - across) / 2;
                const Dt1Tile *t = NULL;
                if (camp.num_floors && tx >= 0 && ty >= 0 && tx < camp.width && ty < camp.height) {
                    const Ds1Cell *cell = ds1_floor(&camp, 0, tx, ty);
                    /* The dirt clearing around the bonfire is in the town's object library. */
                    const Dt1 *library = cell->style == 8 ? &camp_props : &tiles;
                    t = creation_tile(library, ORI_FLOOR, cell->style, cell->sequence);
                }
                ground[row][col] = t ? t : grass;
            }
        ds1_free(&camp);
        loaded = 1;
    }
    for (int row = 0; row < ROWS; row++)
        for (int col = 0; col < COLS; col++) {
            const Dt1Tile *t = ground[row][col];
            int diagonal = row + TOP, across = 2 * (col + LEFT) + (diagonal & 1);
            if (t)
                fb_blit_spans(t->pixels, t->spans, t->img_w, t->img_h,
                              fire_x + (across - 1) * 80, fire_y - 32 + diagonal * 40 + t->img_y);
        }
}

static void draw_creation_walls(void)
{
    static Dt1 walls;
    static int loaded;
    static const struct { int orientation, sequence, x, y; } pieces[] = {
        { ORI_RIGHT_NORTH_CORNER, 2, -214, 143 }, { ORI_LEFT_NORTH_CORNER, 2, -214, 143 },
        { ORI_LEFT_WALL, 0, -294, 183 }, { ORI_RIGHT_WALL, 0, -134, 183 },
        { ORI_RIGHT_NORTH_CORNER, 2, 232, 153 }, { ORI_LEFT_NORTH_CORNER, 2, 232, 153 },
        { ORI_LEFT_WALL, 0, 152, 193 }, { ORI_RIGHT_WALL, 0, 312, 193 },
    };
    if (!loaded) {
        creation_load_tiles("data/global/tiles/act1/outdoors/stonewall.dt1", &walls);
        loaded = 1;
    }
    for (unsigned i = 0; i < sizeof pieces / sizeof *pieces; i++) {
        const Dt1Tile *t = creation_tile(&walls, pieces[i].orientation, 2, pieces[i].sequence);
        if (t)
            fb_blit_spans(t->pixels, t->spans, t->img_w, t->img_h,
                          SCREEN_W / 2 + pieces[i].x - 80, pieces[i].y + 80 + t->img_y);
    }
}

static void draw_creation_prop(const char *path, Sprite *sprite, int x, int y, int tick)
{
    if (!sprite->directions) {
        size_t size;
        uint8_t *raw = fs_read(path, &size);
        if (!raw || dcc_load(raw, size, sprite) != 0) {
            sprite_free(sprite);
            sprite->directions = -1;
        }
        free(raw);
    }
    if (sprite->frames_per_dir > 0) {
        const SpriteFrame *f = sprite_frame(sprite, 0, tick % sprite->frames_per_dir);
        fb_blit_spans(f->pixels, f->spans, f->width, f->height, x + f->off_x, y + f->off_y);
    }
}

static void draw_campfire(int x, int y)
{
    static Sprite fire;
    draw_creation_prop("data/global/objects/rb/tr/rbtrlitonhth.dcc", &fire, x, y, (int)(SDL_GetTicks() / 100));
}

static void draw_creation_fire(int x, int y)
{
    static Sprite loose_rock, round_rock;
    const char *loose = "data/global/objects/ry/tr/rytrlitnuhth.dcc";
    const char *round = "data/global/objects/c7/tr/c7trlitnuhth.dcc";
    draw_creation_prop(loose, &loose_rock, x + 70, y - 28, 0);
    draw_creation_prop(round, &round_rock, x - 83, y - 17, 0);
    draw_campfire(x, y);
    draw_creation_prop(round, &round_rock, x + 96, y + 22, 0);
    draw_creation_prop(loose, &loose_rock, x - 116, y + 30, 0);
}
/* Original LoD front-end frames have their own pivot, independent of
   the small in-world avatars. Keep the 800x600 scene at native scale. */
static void draw_lod_party(int center, int age)
{
    static const int x[] = { 96, 207, 296, 400, 514, 631, 714 };
    static const int y[] = { 324, 336, 329, 309, 328, 339, 348 };
    int left = center - 400;
    int tick = s_ticks / 2;
    const char *bg = "frontend/charactercreationscreenexp";
    if (!left)
        ui_grid(bg, 0, 12, 4, 0, 0);
    else {
        for (int j=0; j<12; ++j) {
            int w,h;
            if (!ui_frame_size(bg,j,&w,&h)) continue;
            int x0=(j%4)*256;
            int start=x0*SCREEN_W/800, end=(x0+w)*SCREEN_W/800;
            ui_frame_scaled(bg,j,start,j/4*256,end-start,h,-1);
        }
    }
    ui_frame_anchor("frontend/groundl",tick%30,center,320,BLEND_ADD);
    ui_frame_anchor("frontend/groundr",tick%30,center,320,BLEND_ADD);
    for (int k = 0; k <= 7; k++) {
        int i = k == 7 ? s_class_sel : k;
        if (k != 7 && i == s_class_sel) continue;
        char path[48];
        snprintf(path,sizeof path,"%snu1",lod_base[i]);
        int count = ui_frame_count(path);
        int frame = count ? tick % count : 0;
        if (k == 7) {
            char active[48];
            snprintf(active,sizeof active,"%sfw",lod_base[i]);
            char fx[48];
            snprintf(fx,sizeof fx,"%sfws",lod_base[i]);
            int waiting=ui_pending(active);
            if (lod_forward_fx(i)) waiting |= ui_pending(fx);
            /* The animation clock must not skip the weapon while reading the SD card. */
            if (waiting) s_class_selected_at=s_ticks;
            int steps = waiting ? 0 : ui_frame_count(active);
            if (steps) {
                char rest[48], glow[48];
                snprintf(rest,sizeof rest,"%snu3",lod_base[i]);
                snprintf(glow,sizeof glow,"%snu3s",lod_base[i]);
                ui_preload(rest);
                if (i==2 || i==5) ui_preload(glow);
                /* Hold the last forward pose until the selected pose is ready. */
                strcpy(path,active);
                frame = age < steps ? age : steps-1;
                if (age >= steps && !ui_pending(rest) &&
                    ((i!=2 && i!=5) || !ui_pending(glow))) {
                    int n = ui_frame_count(rest);
                    if (n) {
                        strcpy(path,rest);
                        frame = (age-steps) % n;
                    }
                }
            }
        }
        int px=center+(x[i]-400)*(SCREEN_W<1064?SCREEN_W:1064)/800;
        ui_frame_anchor(path,frame,px,y[i],-1);
        if (k==7 && lod_forward_fx(i) && strstr(path,"fw")) {
            strcat(path,"s");
            /* Frame indices are shared. Some effects end before the body animation. */
            ui_frame_anchor(path,frame,px,y[i],BLEND_ADD);
        }
        if (k==7 && (i==2 || i==5) && strstr(path,"nu3")) {
            strcat(path,"s");
            ui_frame_anchor(path,frame,px,y[i],BLEND_ADD);
        }
        if (k==7) {
            int ax=px, ay=132;
            fb_fill_rect(ax-3,ay,7,10,COL(R_GOLD,15));
            for(int d=0;d<10;d++)
                fb_fill_rect(ax-9+d,ay+10+d,19-2*d,1,COL(R_GOLD,15));
        }
    }
    ui_frame_anchor("frontend/fire",tick%30,center-16,340,BLEND_ADD);
}

static void draw_class_choice(void)
{
    static const int heights[] = { 414, 338, 287, 260, 260, 287, 338, 414 };
    static const int directions[] = { 13, 13, 14, 15, 1, 2, 3, 3 };
    enum { WALK_TICKS = 16, GESTURE_TICKS = 32, FIRE_Y = 470 };
    const int center = SCREEN_W / 2;
    int age = (int)(s_ticks - s_class_selected_at);
    int selected = creation_class(s_class_sel);
    if (s_classic_scene)
        draw_lod_party(center,age);
    else {
        draw_creation_ground(center, FIRE_Y);
        draw_creation_walls();
    }
    ui_dark_box(22, 20, SCREEN_W - 44, 96);
    font_draw(38, 34, "NEW CHARACTER", 2, COL(R_GRAY, 14));
    font_draw(38, 63, game_class_name(selected), 4, COL(R_GOLD, 15));
    char slot[40];
    snprintf(slot, sizeof slot, tr(s_creator >= 0 ? "PLAYER %d" : "SLOT %d"),
             s_creator >= 0 ? s_creator + 1 : s_creation_slot + 1);
    font_draw(SCREEN_W - 40 - font_width(slot, 2), 34, slot, 2, COL(R_GRAY, 14));
    if (!s_classic_scene) {
        for (int depth = 3; depth >= 0; depth--)
            for (int side = 0; side < 2; side++) {
                int count = s_classic_lod ? 7 : NUM_CLASSES;
                if (s_classic_lod && depth == 3 && side) continue;
                int i = side ? count - 1 - depth : depth;
                int dir = s_classic_lod && side ? i+1 : i;
                int x = 84 + i*(SCREEN_W-168)/(count-1), y = heights[dir];
                int active = i == s_class_sel, pose = CREATION_IDLE, tick = (int)s_ticks, light = 0;
                if (active) {
                    int step = age < WALK_TICKS ? age : WALK_TICKS;
                    light = step * FB_FIRELIGHT_MAX / WALK_TICKS;
                    x += (center - x) * step / (WALK_TICKS * 9);
                    y += (FIRE_Y - y) * step / (WALK_TICKS * 6);
                    if (age < WALK_TICKS) {
                        pose = CREATION_WALK;
                        tick = age;
                    } else if (age < WALK_TICKS + GESTURE_TICKS) {
                        pose = CREATION_GESTURE;
                        tick = age - WALK_TICKS;
                    }
                    const int arrow_y = y - 104;
                    fb_fill_rect(x - 3, arrow_y, 7, 10, COL(R_GOLD, 15));
                    for (int dy = 0; dy < 10; dy++)
                        fb_fill_rect(x - (9 - dy), arrow_y + 10 + dy, 19 - 2 * dy, 1, COL(R_GOLD, 15));
                }
                game_draw_creation_hero(creation_class(i), x, y, directions[dir], pose, tick, light);
                if (active && selected == 2 && pose == CREATION_GESTURE && tick >= 8 && tick < 23) {
                    int width = 17 + tick / 3;
                    uint8_t frost = COL(R_BLUE, tick < 17 ? 15 : 10);
                    fb_line(x - width, y - 10, x, y + 3, frost);
                    fb_line(x, y + 3, x + width, y - 10, frost);
                    fb_line(x - width, y - 10, x - width + 5, y - 32, frost);
                    fb_line(x + width, y - 10, x + width - 5, y - 32, frost);
                }
            }
        draw_creation_fire(center, FIRE_Y);
    }
    ui_dark_box(22, SCREEN_H - 66, SCREEN_W - 44, 44);
    if (!s_eco_game) {
        const char *mode = tr(s_creation_hardcore ? "Hardcore" : "Softcore");
        char hint[100];
        snprintf(hint, sizeof hint, hardcore_available() ? tr("Up / Down: %s") : "%s", mode);
        font_draw_centered(center, SCREEN_H - 64, hint, font_fit(hint, 2, SCREEN_W - 60),
                           s_creation_hardcore ? COL(R_RED, 15) : COL(R_GOLD, 15));
    }
    font_draw_centered(center, SCREEN_H - 45, "Left / Right: Class     A: Name     B: Back", 2, COL(R_GRAY, 15));
}

static void draw_character_name(void)
{
    draw_class_choice();
    if (s_creation_light)
        fb_shade_rect(0, 0, SCREEN_W, SCREEN_H, 16);
    const int x = 128, y = 110, w = SCREEN_W - 2 * x, key_w = (w - 36) / NAME_COLS;
    ui_dark_box(x, y, w, 382);
    font_draw_centered(SCREEN_W / 2, y + 18, "NAME YOUR CHARACTER", 3, COL(R_GOLD, 15));
    font_draw_centered(SCREEN_W / 2, y + 55, s_creation_name[0] ? s_creation_name : "_", 3, COL(R_GRAY, 15));
    for (int i = 0; i < NAME_COLS * NAME_ROWS; i++) {
        int kx = x + 18 + i % NAME_COLS * key_w, ky = y + 106 + i / NAME_COLS * 43;
        char symbol[2] = { i < NAME_ERASE ? k_name_letters[i] : '\0', '\0' };
        const char *key = i == NAME_ERASE ? "DELETE" : i == NAME_DONE ? "CREATE" : symbol;
        uint8_t color = COL(R_GRAY, 14);
        if (i == s_name_key) {
            draw_select_outline(kx, ky, key_w - 3, 38);
            color = COL(R_GOLD, 15);
        }
        if (i == NAME_DONE && strlen(s_creation_name) < 2)
            color = COL(R_GRAY, 8);
        font_draw_centered(kx + key_w / 2, ky + 12, key, font_fit(key, 2, key_w - 8), color);
    }
    if (input_roster_keyboard(s_creator >= 0 ? s_creator : s_picking)) {
        char hint[96];
        snprintf(hint, sizeof hint, "Enter: %s    %s: %s", tr("CREATE"), tr("Retroceso"), tr("DELETE"));
        font_draw_centered(SCREEN_W / 2, y + 337, hint, font_fit(hint, 2, w - 24), COL(R_GRAY, 15));
    } else {
        font_draw_centered(SCREEN_W / 2, y + 337, "2-15 characters     A: Select     B: Class", 2, COL(R_GRAY, 15));
    }
}

/* El panel de cinemáticas de la expansión (cinematicsselectionexp: siete
   filas y el botón de abajo, 326x427), sobre la pantalla principal */
static void draw_cinema(void)
{
    draw_menu_background();
    draw_logo();
    const int x = (SCREEN_W - 326) / 2, y = 140;
    ui_frame("frontend/cinematicsselectionexp", 0, x, y);
    ui_frame("frontend/cinematicsselectionexp", 1, x + 256, y);
    ui_frame("frontend/cinematicsselectionexp", 2, x, y + 256);
    ui_frame("frontend/cinematicsselectionexp", 3, x + 256, y + 256);
    font_draw_centered(x + 163, y + 24, "ELEGÍ UNA CINEMÁTICA", FONT_EXOCET, COL(R_GOLD, 15));
    int n = cinema_count();
    for (int i = 0; i <= n; i++) {
        int last = i == n, cy = last ? y + 392 : y + 81 + i * 43; /* el centro de cada fila del dibujo */
        const char *text = last ? "CANCELAR" : cinema_title(i);
        int ok = last || cinema_seen(i), fy = cy - font_height(FONT_EXOCET) / 2;
        font_draw_centered(x + 163, fy, text, FONT_EXOCET,
                           !ok ? COL(R_STONE, 6) : i == s_movie_sel ? COL(R_GOLD, 15) : COL(R_GRAY, 14));
        if (i == s_movie_sel)
            draw_pentagrams(x + 163, cy, font_width(text, FONT_EXOCET), 22);
    }
    font_draw_centered(SCREEN_W / 2, SCREEN_H - 30, "A: ver     B: volver     (las que todavía no se vieron no se pueden elegir)",
                       1, COL(R_GRAY, 13));
}

static void draw_hardcore_warning(void)
{
    draw_class_choice();
    if (s_creation_light)
        fb_shade_rect(0, 0, SCREEN_W, SCREEN_H, 16);
    const int cx = SCREEN_W / 2, w = SCREEN_W < 680 ? SCREEN_W - 40 : 640;
    ui_dark_box(cx - w / 2, HC_TOP, w, 260);
    font_draw_centered(cx, HC_TOP + 16, tr("Hardcore"), FONT_EXOCET, COL(R_RED, 15));
    font_draw_centered(cx, HC_TOP + 50, s_creation_name, 3, COL(R_GOLD, 15));
    const char *lines[] = { tr("Death is permanent. You cannot respawn."),
                            tr("Hardcore and Softcore have separate shared stashes.") };
    for (int i = 0; i < 2; i++)
        font_draw_centered(cx, HC_TOP + 89 + i * 30, lines[i], font_fit(lines[i], 3, w - 24), COL(R_GRAY, 15));
    const char *choices[] = { tr("VOLVER"), tr("Create Hardcore character") };
    for (int i = 0; i < 2; i++) {
        int font = font_fit(choices[i], 3, 312);
        int mid = HC_CHOICE_Y + i * HC_ROW + HC_ROW / 2;
        font_draw_centered(cx, mid - font_height(font) / 2, choices[i], font,
                           i == s_confirm_hardcore ? COL(R_GOLD, 15) : COL(R_GRAY, 13));
        if (i == s_confirm_hardcore)
            draw_pentagrams(cx, mid, font_width(choices[i], font), 22);
    }
}

static void draw_delete(void)
{
    draw_slots();
    const SlotInfo *info = &s_info[s_slot_sel];
    ui_dark_box(200, 200, 400, 150);
    char text[96];
    char name[128]; game_display_name(name,sizeof name,info->name,info->cls,info->hardcore,info->honor);
    snprintf(text, sizeof text, tr("¿Borrar %s de nivel %d?"), name, info->level);
    font_draw_centered(SCREEN_W / 2, 220, text, font_fit(text, 3, 380), COL(R_GOLD, 15));
    font_draw_centered(SCREEN_W / 2, 250, "Se pierde todo: nivel, equipo y oro", 1, COL(R_GRAY, 14));
    static const char *const opts[2] = { "SÍ, BORRAR", "NO" };
    for (int i = 0; i < 2; i++) {
        int y = 280 + i * 30;
        font_draw_centered(SCREEN_W / 2, y, opts[i], FONT_EXOCET, i == s_delete_sel ? COL(R_RED, 14) : COL(R_GRAY, 13));
        if (i == s_delete_sel)
            draw_pentagrams(SCREEN_W / 2, y + font_height(FONT_EXOCET) / 2, font_width(opts[i], FONT_EXOCET), 22);
    }
}

/* Los idiomas, cada uno con su nombre en su idioma (las letras que no están
   en las fuentes del original salen de la .ttf del Resurrected) */
static void draw_languages(void)
{
    draw_menu_background();
    int h = 70 + LANG_COUNT * 24 + 40, y0 = (SCREEN_H - h) / 2;
    char language[96];
    language_menu_label(language, sizeof language);
    ui_dark_box((SCREEN_W - 360) / 2, y0, 360, h);
    font_draw_centered(SCREEN_W / 2, y0 + 16, language,
                       font_fit(language, FONT_EXOCET, 328), COL(R_GOLD, 15));
    for (int i = 0; i < LANG_COUNT; i++) {
        int y = y0 + 56 + i * 24;
        uint8_t c = i == s_lang_sel ? COL(R_GOLD, 15) : i == lang_current() ? COL(R_GRAY, 15) : COL(R_GRAY, 12);
        font_draw_centered(SCREEN_W / 2, y, lang_name(i), FONT_FORMAL, c);
        if (i == s_lang_sel)
            draw_pentagrams(SCREEN_W / 2, y + font_height(FONT_FORMAL) / 2, font_width(lang_name(i), FONT_FORMAL), 20);
    }
    /* Las voces y las cinemáticas son las del idioma que se importó */
    const char *inst = lang_installed();
    int ly = y0 + h - 34;
    if (inst[0] && strcmp(inst, lang_code(s_lang_sel)) != 0) {
        char buf[128];
        snprintf(buf, sizeof buf, tr("Las voces siguen en %s (el idioma que se importó)"), lang_name(lang_find(inst)));
        font_draw_centered(SCREEN_W / 2, ly, buf, 1, COL(R_STONE, 13));
    }
    font_draw_centered(SCREEN_W / 2, ly + 16, "A: elegir (el juego vuelve a arrancar)     B: volver", 1, COL(R_GRAY, 14));
}

/* La dificultad: las tres, con las cerradas apagadas */
static void draw_difficulty(void)
{
    draw_slots();
    ui_dark_box(150, 180, 334, 200);
    font_draw_centered(317, 196, "ELEGÍ LA DIFICULTAD", FONT_EXOCET, COL(R_GOLD, 15));
    for (int i = 0; i < 3; i++) {
        int y = 240 + i * 34, open = i <= s_diff_max;
        font_draw_centered(317, y, k_diffs[i], FONT_EXOCET,
                           !open ? COL(R_STONE, 6) : i == s_diff_sel ? COL(R_GOLD, 15) : COL(R_GRAY, 13));
        if (i == s_diff_sel)
            draw_pentagrams(317, y + font_height(FONT_EXOCET) / 2, font_width(k_diffs[i], FONT_EXOCET), 22);
    }
    if (s_diff_max < 2)
        font_draw_centered(317, 334, "Se abre al vencer a Baal en la anterior", 1, COL(R_STONE, 12));
    /* (en violeta, el color del terror) */
    font_draw_centered(317, 348, s_terror ? "Izq. / der.: zonas de terror SÍ" : "Izq. / der.: zonas de terror NO", 1,
                       s_terror ? g_text_shift[11][COL(R_GRAY, 15)] : COL(R_STONE, 12));
    font_draw_centered(317, 362, "A: jugar     B: volver", 1, COL(R_GRAY, 14));
}

/* Un menú como el principal (el fondo, el logo y los botones de piedra con los pentagramas): arriba,
   lo que se eligió antes; abajo de los botones, qué es el marcado (renglones separados por \n) */
static void draw_choice(const char *title, uint8_t title_col, const char *const *opts, int n, int sel, const char *info)
{
    draw_menu_background();
    draw_logo();
    font_draw_centered(SCREEN_W / 2, 233, title, FONT_EXOCET, title_col);
    for (int i = 0; i < n; i++)
        draw_wide_button((SCREEN_W - WIDE_MENU_WIDTH) / 2, WIDE_MENU_TOP + i * WIDE_MENU_ROW, opts[i], i == sel);
    int y = 262 + n * 35 + 12;
    while (info && *info) {
        char line[160];
        size_t len = strcspn(info, "\n");
        snprintf(line, sizeof line, "%.*s", (int)(len < sizeof line ? len : sizeof line - 1), info);
        font_draw_centered(SCREEN_W / 2, y, line, 1, COL(R_GRAY, 14));
        y += 16;
        info += len + (info[len] == '\n');
    }
    font_draw_centered(SCREEN_W / 2, SCREEN_H - 30, "A: elegir     B: volver", 1, COL(R_GRAY, 13));
    if (s_note_ticks > 0)
        font_draw_centered(SCREEN_W / 2, SCREEN_H - 52, s_note, font_fit(s_note, 2, SCREEN_W - 20), COL(R_RED, 13));
}

/* La historia o el Eco del Odio (uno o dos jugadores, o la partida en red que se crea) */
static void draw_play(void)
{
    static const char *const k_info[3] = {
        "Los cinco actos de la historia, de Normal a Infierno.",
        "Oleadas sin fin en una arena al azar, cada una más difícil.\n"
        "Cada cinco oleadas, un jefe de la historia. Morir termina la corrida.\n"
        "La experiencia, el oro y los objetos vuelven a tu personaje.",
        NULL,
    };
    /* (los renglones se traducen de a uno: el texto de cada uno es el que está en las tablas) */
    char info[512] = "";
    if (k_info[s_play_sel]) {
        const char *s = k_info[s_play_sel];
        while (*s) {
            char line[160];
            size_t len = strcspn(s, "\n");
            snprintf(line, sizeof line, "%.*s", (int)(len < sizeof line ? len : sizeof line - 1), s);
            snprintf(info + strlen(info), sizeof info - strlen(info), "%s%s", info[0] ? "\n" : "", tr(line));
            s += len + (s[len] == '\n');
        }
    }
    char title[64];
    if (s_play_net)
        snprintf(title, sizeof title, "%s", tr("CREAR PARTIDA"));
    else
        snprintf(title, sizeof title, "%s", tr(s_players > 1 ? "LOCAL CO-OP" : "UN JUGADOR"));
    draw_choice(title, COL(R_GOLD, 15), k_play_opts, 3, s_play_sel, info);
}

/* La red local: crear la partida o unirse a una */
static void draw_net(void)
{
    static const char *const k_info[3] = {
        "Creás la partida: las otras máquinas de la red la encuentran solas.",
        "Buscás una partida que se creó en otra máquina de esta red.",
        NULL,
    };
    draw_choice(tr("RED LOCAL"), COL(R_GOLD, 15), k_net_opts, 3, s_net_sel, k_info[s_net_sel] ? tr(k_info[s_net_sel]) : NULL);
}

/* Las partidas que contestaron en la red local: un botón cada una (con su dirección) y volver */
static void draw_find(void)
{
#ifndef __EMSCRIPTEN__
    if (!s_net_found_n) {
        const char *title = tr("Host IP");
        if (s_ip_edit) {
            char address[64], parts[4][12];
            for (int i=0;i<4;i++)
                snprintf(parts[i],sizeof parts[i],i==s_ip_part ? "[%d]" : "%d",s_ip_value[i]);
            snprintf(address,sizeof address,"%s.%s.%s.%s",parts[0],parts[1],parts[2],parts[3]);
            const char *edit[] = { address };
            draw_choice(title,COL(R_GOLD,15),edit,1,0,tr("Left/right: select   Up/down: change"));
        } else {
            const char *options[] = { title, "VOLVER" };
            char status[160];
            snprintf(status,sizeof status,"%s%s%s",*s_ip_target && !s_ip_retry ? tr("No reply") :
                     tr("Buscando partidas en la red..."),*s_ip_target ? "  " : "",s_ip_target);
            draw_choice(tr("UNIRSE A UNA PARTIDA"),COL(R_GOLD,15),options,2,s_net_find_sel,status);
        }
        return;
    }
#endif
    const char *opts[FIND_SHOWN + 1];
    char labels[FIND_SHOWN][112];
    for (int i = 0; i < s_net_found_n; i++) {
        int running = s_net_found_mode[i] & NET_DISCOVERY_RUNNING;
        snprintf(labels[i], sizeof labels[i], "%s  %d  %s", s_net_found[i],
                 s_net_found_players[i], tr(running ? "In progress" : "Lobby"));
        opts[i] = labels[i];
    }
    opts[s_net_found_n] = "VOLVER";
    char info[128];
    if (s_net_found_n == 0)
        snprintf(info, sizeof info, "%s", tr("Buscando partidas en la red..."));
    else if (s_net_find_sel < s_net_found_n && ((s_net_found_mode[s_net_find_sel] & (NET_DISCOVERY_RUNNING|NET_DISCOVERY_JOINABLE)) == NET_DISCOVERY_RUNNING))
        snprintf(info, sizeof info, "%s", tr("Joining a game in progress is unavailable."));
    else if (s_net_find_sel < s_net_found_n)
        snprintf(info, sizeof info, tr(s_net_found_mode[s_net_find_sel] & NET_DISCOVERY_ECO ? "Eco del Odio (jugadores: %d)" :
                 s_net_found_mode[s_net_find_sel] & NET_MODE_HARDCORE ? "Hardcore (players: %d)" : "Historia (jugadores: %d)"),
                 s_net_found_players[s_net_find_sel]);
    else
        info[0] = '\0';
    draw_choice(tr("UNIRSE A UNA PARTIDA"), COL(R_GOLD, 15), opts, s_net_found_n + 1, s_net_find_sel, info);
}

static void lobby_text(int y, int width, const char *text, int font, uint8_t color)
{
    char clipped[256];
    font = font_fit(text, font, width);
    text = font_shorten(text, font, width, clipped, sizeof clipped);
    font_draw_centered(SCREEN_W / 2, y, text, font, color);
}

static void seat_text(int center, int y, int width, const char *label, int font, uint8_t color)
{
    char clipped[128];
    font = font_fit(label, font, width);
    label = font_shorten(label, font, width, clipped, sizeof clipped);
    font_draw_centered(center, y, label, font, color);
}

/* Small terrain previews are cached as indexed pixels. The tilesets are
   released after sampling so the lobby does not keep level art in memory. */
enum { SEAT_GROUND_W = 256, SEAT_GROUND_H = 94, SEAT_GROUND_CENTER_Y = 67, SEAT_GROUND_SHADES = 12 };
enum { SEAT_GROUND_BONFIRE = NUM_CLASSES, SEAT_BONFIRE_Y = 58 };
static const struct {
    int act;
    const char *preset;
    int x, y;
    int shift_x, shift_y;
} k_seat_ground[NUM_CLASSES + 1] = {
    [0] = { 5, "expansion/siege/snowbarrba1.ds1", 2, 11, 0, 0 },
    [1] = { 1, "act1/outdoors/4rock.ds1", 5, 4, 0, 0 },
    [2] = { 2, "act2/arcane/summn.ds1", 2, 4, 0, -40 },
    [3] = { 1, "act1/monastry/facade1.ds1", 28, 16, -26, 0 },
    [4] = { 1, "act1/graveyard/gravey.ds1", 11, 9, 0, 0 },
    [5] = { 1, "act1/town/towne1.ds1", 32, 16, 12, 8 },
    [6] = { 3, "act3/jungle/bogew.ds1", 14, 17, 0, 0 },
    [7] = { 4, "act4/lava/lavans.ds1", 14, 15, 12, 30 },
    /* The DS1 places the bonfire at subtile (157,82), two subtiles in
       along each axis from tile (31,16). The floor includes the stone ring. */
    [SEAT_GROUND_BONFIRE] = { 1, "act1/town/towne1.ds1", 31, 16, 0, TILE_H / 2 - 2 * SUBTILE_H },
};

static void seat_ground_stamp(uint8_t *dst, const uint8_t *pixels, int width, int height,
                              int x, int y, int draw_width, int draw_height)
{
    for (int dy = 0; dy < draw_height; dy++) {
        int py = y + dy;
        if (py < 0 || py >= SEAT_GROUND_H)
            continue;
        const uint8_t *row = pixels + ((2 * dy + 1) * height / (2 * draw_height)) * width;
        for (int dx = 0; dx < draw_width; dx++) {
            int px = x + dx;
            uint8_t color = row[(2 * dx + 1) * width / (2 * draw_width)];
            if (color && px >= 0 && px < SEAT_GROUND_W)
                dst[py * SEAT_GROUND_W + px] = color;
        }
    }
}

static void seat_ground_object(uint8_t *image, const char *path, int cx, int cy, int width)
{
    size_t size;
    uint8_t *raw = fs_read(path, &size);
    Sprite sprite = { 0 };
    if (raw && dcc_load(raw, size, &sprite) == 0 && sprite.frames_per_dir > 0) {
        const SpriteFrame *frame = sprite_frame(&sprite, 0, 0);
        if (frame && frame->width > 0 && frame->height > 0) {
            int height = frame->height * width / frame->width;
            seat_ground_stamp(image, frame->pixels, frame->width, frame->height,
                              cx - width / 2, cy - height / 2, width, height);
        }
    }
    sprite_free(&sprite);
    free(raw);
}

static void seat_summoner_symbols(uint8_t *image)
{
    static const int glyph_offset[7][2] = {
        { 0, -53 }, { 86, -33 }, { 120, 3 }, { 66, 40 },
        { -26, 53 }, { -113, 26 }, { -103, -23 }
    };
    for (int i = 0; i < 7; i++) {
        char path[80];
        snprintf(path, sizeof path, "data/global/objects/7%c/tr/7%ctrlitnuhth.dcc", 'a' + i, 'a' + i);
        seat_ground_object(image, path, SEAT_GROUND_W / 2 + glyph_offset[i][0],
                           SEAT_GROUND_CENTER_Y + glyph_offset[i][1], 40);
    }
    seat_ground_object(image, "data/global/objects/tt/tr/tttrlitnuhth.dcc", SEAT_GROUND_W / 2 + 70, SEAT_GROUND_CENTER_Y - 60, 43);
}

static const Dt1Tile *seat_ground_tile(const Dt1 *tiles, int count, const Ds1Cell *cell)
{
    if (!cell->prop1 || cell->hidden)
        return NULL;
    for (int i = 0; i < count; i++) {
        const Dt1Tile *tile = creation_tile(&tiles[i], cell->type, cell->style, cell->sequence);
        if (tile && tile->img_w > 0 && tile->img_h > 0)
            return tile;
    }
    return NULL;
}

static int seat_ground_load(int cls, uint8_t *image)
{
    enum { RADIUS = 5, TILE_WIDTH = TILE_W, TILE_HEIGHT = TILE_H };
    char path[256];
    snprintf(path, sizeof path, "data/global/tiles/%s", k_seat_ground[cls].preset);
    size_t size;
    uint8_t *raw = fs_read(path, &size);
    Ds1 preset = { 0 };
    int ok = raw && ds1_load(raw, size, &preset) == 0;
    free(raw);
    if (!ok)
        return 0;

    Dt1 *tiles = calloc((size_t)preset.num_files, sizeof *tiles);
    if (!tiles) {
        ds1_free(&preset);
        return 0;
    }
    int count = 0;
    for (int i = 0; i < preset.num_files; i++) {
        map_dt1_path(preset.files[i], path, sizeof path);
        if (creation_load_tiles(path, &tiles[count]))
            count++;
    }

    /* Preserve the original DS1 arrangement, including its second floor
       layer (the stone walkway sits on top of the River of Flame's lava). */
    const int origin_x = SEAT_GROUND_W / 2 + k_seat_ground[cls].shift_x;
    const int center_y = cls == SEAT_GROUND_BONFIRE ? SEAT_BONFIRE_Y : SEAT_GROUND_CENTER_Y;
    const int origin_y = center_y + k_seat_ground[cls].shift_y;
    int drawn = 0;
    for (int layer = 0; layer < preset.num_floors; layer++)
        for (int dy = -RADIUS; dy <= RADIUS; dy++)
            for (int dx = -RADIUS; dx <= RADIUS; dx++) {
                int tx = k_seat_ground[cls].x + dx, ty = k_seat_ground[cls].y + dy;
                if (tx < 0 || ty < 0 || tx >= preset.width || ty >= preset.height)
                    continue;
                const Dt1Tile *tile = seat_ground_tile(tiles, count, ds1_floor(&preset, layer, tx, ty));
                if (!tile)
                    continue;
                int x = origin_x + (dx - dy - 1) * TILE_WIDTH / 2;
                int y = origin_y + (dx + dy - 1) * TILE_HEIGHT / 2;
                seat_ground_stamp(image, tile->pixels, tile->img_w, tile->img_h,
                                  x, y + tile->img_y, tile->img_w, tile->img_h);
                drawn = 1;
            }

    /* Include backdrop walls from the same crop, behind the character. */
    const int paladin = cls == 3;
    const int necromancer = cls == 4;
    const int last_diagonal = paladin || necromancer ? 1 : 0;
    const int last_orientation = paladin ? ORI_RIGHT_DOOR : ORI_SOUTH_CORNER;
    for (int diagonal = -RADIUS; diagonal <= last_diagonal; diagonal++)
        for (int dx = -RADIUS; dx <= RADIUS; dx++) {
            int dy = diagonal - dx;
            int tx = k_seat_ground[cls].x + dx, ty = k_seat_ground[cls].y + dy;
            if (ty < 0 || tx < 0 || ty >= preset.height || tx >= preset.width)
                continue;
            for (int layer = 0; layer < preset.num_walls; layer++) {
                const Ds1Cell *cell = ds1_wall(&preset, layer, tx, ty);
                int gravestone = necromancer && cell->type == ORI_PILLAR;
                if (!gravestone && (cell->type < ORI_LEFT_WALL || cell->type > last_orientation))
                    continue;
                const Dt1Tile *tile = seat_ground_tile(tiles, count, cell);
                if (!tile)
                    continue;
                int x = origin_x + (dx - dy - 1) * TILE_WIDTH / 2;
                int y = origin_y + (diagonal + 1) * TILE_HEIGHT / 2 +
                        tile->img_y;
                seat_ground_stamp(image, tile->pixels, tile->img_w, tile->img_h,
                                  x, y, tile->img_w, tile->img_h);
            }
        }

    if (drawn && cls == 2)
        seat_summoner_symbols(image);

    for (int i = 0; i < count; i++)
        dt1_free(&tiles[i]);
    free(tiles);
    ds1_free(&preset);
    return drawn;
}

static const uint8_t (*seat_ground_palette(int act))[256]
{
    static uint8_t lookup[5][SEAT_GROUND_SHADES][256];
    static uint32_t previous[5][256];
    static int loaded[5];
    int index = act - 1;
    if (!loaded[index] || memcmp(previous[index], g_fb.pal, sizeof g_fb.pal) != 0) {
        char path[64];
        size_t size;
        uint32_t source[256];
        snprintf(path, sizeof path, "data/global/palette/act%d/pal.dat", act);
        uint8_t *raw = fs_read(path, &size);
        if (!raw || pal_load(raw, size, source) != 0)
            memcpy(source, g_fb.pal, sizeof source);
        free(raw);
        for (int shade = 0; shade < SEAT_GROUND_SHADES; shade++)
            for (int base = 0; base < 256; base++) {
                int r = (int)(source[base] >> 16 & 255) * shade / (SEAT_GROUND_SHADES - 1);
                int g = (int)(source[base] >> 8 & 255) * shade / (SEAT_GROUND_SHADES - 1);
                int b = (int)(source[base] & 255) * shade / (SEAT_GROUND_SHADES - 1);
                int best = 256 * 256 * 3, closest = 0;
                for (int i = 0; i < 256; i++) {
                    int dr = r - (int)(g_fb.pal[i] >> 16 & 255);
                    int dg = g - (int)(g_fb.pal[i] >> 8 & 255);
                    int db = b - (int)(g_fb.pal[i] & 255);
                    int distance = dr * dr + dg * dg + db * db;
                    if (distance < best) {
                        best = distance;
                        closest = i;
                    }
                }
                lookup[index][shade][base] = (uint8_t)closest;
            }
        memcpy(previous[index], g_fb.pal, sizeof g_fb.pal);
        loaded[index] = 1;
    }
    return lookup[index];
}

static void seat_ground_into(int cls, int x, int y, int width, uint8_t *pixels)
{
    static uint8_t ground[NUM_CLASSES + 1][SEAT_GROUND_W * SEAT_GROUND_H];
    static int loaded[NUM_CLASSES + 1];
    if (!loaded[cls])
        loaded[cls] = seat_ground_load(cls, ground[cls]) ? 1 : -1;
    if (loaded[cls] < 0)
        return;

    const uint8_t (*palette)[256] = seat_ground_palette(k_seat_ground[cls].act);
    int radius = (width < SEAT_GROUND_W ? width : SEAT_GROUND_W) / 2;
    /* Leave room for the arch and gravestones above the floor fade. */
    int black = palette[0][0];
    /* Keep more of the dirt clearing lit around the bonfire. */
    int fade = cls == SEAT_GROUND_BONFIRE ? 72 : 152;
    fb_fill_rect(x, y, width, SEAT_GROUND_H, (uint8_t)black);
    for (int row = 0; row < SEAT_GROUND_H; row++) {
        int dy = row - (cls == SEAT_GROUND_BONFIRE ? SEAT_BONFIRE_Y : SEAT_GROUND_CENTER_Y);
        int radius_y = cls == SEAT_GROUND_BONFIRE ? 34 : 25;
        if (dy < 0 && cls == 3)
            radius_y = 64;
        if (dy < 0 && cls == 4)
            radius_y = 45;
        for (int dx = -radius; dx < radius; dx++) {
            int distance = dx * dx * 256 / (radius * radius) + dy * dy * 256 / (radius_y * radius_y);
            if (distance >= 256)
                continue;
            uint8_t pixel = ground[cls][row * SEAT_GROUND_W + SEAT_GROUND_W / 2 + dx];
            if (!pixel)
                continue;
            int shade = (256 - distance) * (SEAT_GROUND_SHADES - 1) / fade;
            if (shade >= SEAT_GROUND_SHADES)
                shade = SEAT_GROUND_SHADES - 1;
            pixels[(y + row) * SCREEN_W + x + width / 2 + dx] = palette[shade][pixel];
        }
    }
}

static void draw_seat_ground(int cls, int x, int y, int width)
{
    seat_ground_into(cls,x,y,width,g_fb.px);
}

void menu_profile_ground(int cls,int x,int y,uint8_t *pixels)
{
    seat_ground_into(cls,x-SEAT_GROUND_W/2,y-SEAT_GROUND_CENTER_Y,SEAT_GROUND_W,pixels);
}

static void draw_bonfire_scene(int center, int y, int width)
{
    draw_seat_ground(SEAT_GROUND_BONFIRE, center - width / 2, y, width);
    draw_campfire(center, y + SEAT_BONFIRE_Y);
}

static void draw_save_grid(void)
{
    int cols = save_grid_columns(), width = save_grid_width(), first = save_grid_first();
    int count = slot_row_count(), selected = slot_row(s_slot_sel);
    for (int i = 0; i < SAVE_GRID_ROWS * cols && first + i < count; i++) {
        int entry = slot_at_row(first + i);
        int x = SAVE_GRID_X + (i % cols) * (width + SAVE_GRID_GAP);
        int y = SAVE_GRID_TOP + (i / cols) * SAVE_GRID_ROW;
        int center = x + width / 2;
        ui_dark_box(x, y, width, SAVE_GRID_ROW - SAVE_GRID_GAP);
        if (first + i == selected)
            draw_select_outline(x, y, width, SAVE_GRID_ROW - SAVE_GRID_GAP);
        int ground_y = y + 23, feet_y = ground_y + SEAT_GROUND_CENTER_Y;
        if (entry == CREATE_ROW) {
            if (!s_eco_game)
                draw_bonfire_scene(center, ground_y, width - 10);
            const char *label = tr(s_eco_game ? "NO CHARACTERS AVAILABLE" : "CREATE NEW CHARACTER");
            font_draw_centered(center, y + 125, label, font_fit(label, 3, width - 20), COL(R_GOLD, 15));
        } else {
            const SlotInfo *info = &s_info[entry];
            draw_seat_ground(info->cls, x + 5, ground_y, width - 10);
            game_draw_slot_hero(entry + 1, center + (info->cls == 3 ? 6 : 0),
                                feet_y + (info->cls == 3 ? 3 : 0), (int)(SDL_GetTicks() / 50));
            char name[128]; game_display_name(name,sizeof name,info->name,info->cls,info->hardcore,info->honor);
            font_draw_centered(center, y + 125, name, font_fit(name, 3, width - 20), COL(R_GOLD, 15));
            char line[96];
            snprintf(line, sizeof line, tr("Nivel %d  %s"), info->level, game_class_name(info->cls));
            font_draw_centered(center, y + 142, line, font_fit(line, 2, width - 20), COL(R_GRAY, 15));
            if (info->hardcore) {
                const char *status = tr(info->fallen ? "Fallen Hardcore character" : "Hardcore");
                font_draw_centered(center, y + 155, status, font_fit(status, 2, width - 20), COL(R_RED, 15));
            } else if (s_eco_game) {
                snprintf(line, sizeof line, tr("Mejor oleada: %d"), info->eco_best);
                font_draw_centered(center, y + 163, line, font_fit(line, 1, width - 20), COL(R_GRAY, 13));
            }
        }
    }
    if (count > SAVE_GRID_ROWS * cols) {
        char position[40];
        snprintf(position, sizeof position, "%d / %d", selected + 1, count);
        font_draw_centered(SCREEN_W / 2, 452, position, 2, COL(R_GRAY, 15));
    }
}

static void draw_seat_hero(int entry, int cls, int center, int y, int width, int gesture_tick)
{
    enum { HEADROOM = 23, SOURCE_H = SEAT_GROUND_H + HEADROOM };
    int source_width = (width - 26) * 2 / 3;
    int dest_width = source_width * 3 / 2;
    int x = center - dest_width / 2;
    int anchor = x + source_width / 2 + (cls == 3 ? 6 : 0);
    int feet_y = y + HEADROOM + SEAT_GROUND_CENTER_Y + (cls == 3 ? 3 : 0);
    draw_seat_ground(cls, x, y + HEADROOM, source_width);
    if (s_info[entry].used)
        game_draw_lobby_hero(entry + 1, anchor, feet_y, (int)(SDL_GetTicks() / 50), gesture_tick);
    else
        game_draw_class_hero(cls, anchor, feet_y, (int)(SDL_GetTicks() / 50));

    /* Scale the complete scene together, working backwards to avoid overwriting it. */
    for (int row = SOURCE_H * 3 / 2 - 1; row >= 0; row--) {
        uint8_t *dst = g_fb.px + (y + row) * SCREEN_W + x;
        const uint8_t *src = g_fb.px + (y + row * 2 / 3) * SCREEN_W + x;
        for (int col = dest_width - 1; col >= 0; col--)
            dst[col] = src[col * 2 / 3];
    }
}

static void draw_seats(void)
{
    static const uint8_t colors[MAX_LOCAL] = { R_GOLD, R_PARTY_CYAN, R_GRASS, R_RED };
    const int margin = 26, gap = 12, top = 104, height = 416;
    int width = (SCREEN_W - 2 * margin - (s_seat_limit - 1) * gap) / s_seat_limit;
    draw_menu_background();
    lobby_text(56, SCREEN_W - 60, "LOCAL CO-OP", FONT_EXOCET, COL(R_GOLD, 15));
    fb_fill_rect(margin - 4, top - 4, SCREEN_W - 2 * margin + 8, height + 8, COL(R_STONE, 0));

    for (int i = 0; i < s_seat_limit; i++) {
        int x = margin + i * (width + gap), center = x + width / 2;
        int connected = i < s_seats_joined && input_roster_ready(i);
        uint8_t accent = COL(connected ? colors[i] : R_GRAY, 15);
        fb_fill_rect(x, top, width, height, COL(R_STONE, 1));
        if (connected)
            draw_select_outline(x, top, width, height);
        else {
            fb_hline(x, x + width - 1, top, COL(R_STONE, 9));
            fb_hline(x, x + width - 1, top + height - 1, COL(R_STONE, 9));
        }
        fb_fill_rect(x + 4, top + 5, width - 8, 3, accent);

        char label[128];
        snprintf(label, sizeof label, tr("PLAYER %d"), i + 1);
        seat_text(center, top + 22, width - 24, label, 2, accent);
        fb_hline(x + 16, x + width - 17, top + 54, COL(R_STONE, 10));
        if (!connected) {
            snprintf(label, sizeof label, tr("PLAYER %d - PRESS A BUTTON TO JOIN"), i + 1);
            seat_text(center, top + 191, width - 24, label, 2, accent);
            seat_text(center, top + 221, width - 24, "Enter: WASD", 1, accent);
            snprintf(label, sizeof label, "%s: %s", tr("Right Ctrl"), tr("TECLADO"));
            seat_text(center, top + 241, width - 24, label, 1, accent);
            continue;
        }

        const int chosen = s_slots[i], entry = chosen ? chosen - 1 : s_seat_cursor[i];
        if (entry != CREATE_ROW || !s_eco_game)
            fb_fill_rect(x + 4, top + 55, width - 8, 236, COL(R_GRAY, 0));
        if (!chosen) {
            fb_line(center - 8, top + 87, center, top + 79, accent);
            fb_line(center, top + 79, center + 8, top + 87, accent);
            fb_line(center - 8, top + 280, center, top + 288, accent);
            fb_line(center, top + 288, center + 8, top + 280, accent);
        }
        if (entry == CREATE_ROW) {
            if (!s_eco_game)
                draw_bonfire_scene(center, top + 131, width - 32);
            seat_text(center, top + (s_eco_game ? 162 : 293), width - 24,
                      tr(s_eco_game ? "NO CHARACTERS AVAILABLE" : "CREATE NEW CHARACTER"),
                      s_eco_game ? FONT_EXOCET : 3, accent);
        } else {
            const SlotInfo *info = &s_info[entry];
            int cls = chosen ? s_classes[i] : info->cls;
            int gesture_tick = chosen ? (int)(s_ticks - s_seat_chosen_at[i]) : -1;
            draw_seat_hero(entry, cls, center, top + 91, width, gesture_tick);
            char titled[128];
            seat_text(center, top + 293, width - 24,
                      info->used ? slot_label(info,titled,sizeof titled) :
                      chosen && s_seat_names[i][0] ? s_seat_names[i] : game_class_name(cls), 3, accent);
            snprintf(label, sizeof label, tr("Nivel %d  %s"),
                     info->used ? info->level : 1, game_class_name(cls));
            seat_text(center, top + 327, width - 24, label, 2, COL(R_GRAY, 15));
        }
        fb_hline(x + 16, x + width - 17, top + 361, COL(R_STONE, 10));
        if (chosen) {
            seat_text(center, top + 378, width - 24, "LISTO", 2, accent);
        } else {
            snprintf(label, sizeof label, "%d / %d", slot_row(entry) + 1, slot_row_count());
            seat_text(center, top + 378, width - 24, label, 2, COL(R_GRAY, 15));
        }
    }
    int ready = s_slots[0] != 0;
    for (int i = 0; i < s_seats_joined; i++)
        ready &= s_slots[i] != 0 && input_roster_ready(i);
    lobby_text(546, SCREEN_W - 60, ready ? "A: jugar     B: volver" :
               "A: elegir     B: volver", 2, COL(R_GRAY, 15));
    if (s_note_ticks > 0)
        lobby_text(574, SCREEN_W - 60, s_note, 2, COL(R_RED, 14));
}

static void draw_lobby(void)
{
    draw_menu_background();
    int host = net_role() == NET_HOST;
    int width = SCREEN_W - 48;
    if (width > 720)
        width = 720;
    int x = (SCREEN_W - width) / 2, y = 124, h = 388, text_w = width - 36;
    fb_fill_rect(x, y, width, h, COL(R_STONE, 1));
    draw_select_outline(x, y, width, h);
    lobby_text(146, text_w, host ? "TU PARTIDA EN LA RED" : "SALA DE ESPERA", FONT_EXOCET, COL(R_GOLD, 15));
    char t[224];
    if (host) {
        snprintf(t, sizeof t, tr("Las otras máquinas la encuentran solas (esta es %s)"), net_my_ip());
        lobby_text(182, text_w, t, 1, COL(R_GRAY, 14));
    }
    fb_hline(x + 18, x + width - 19, 201, COL(R_GOLD, 7));

    static const uint8_t k_col[MAX_PLAYERS] = { R_GOLD, R_BLUE, R_GRASS, R_RED, R_CLOTH, R_SKIN, R_WOOD, R_GRAY };
    int cls[MAX_PLAYERS], lvl[MAX_PLAYERS], own[MAX_PLAYERS], dmax[MAX_PLAYERS];
    int n = net_lobby(cls, lvl, own, dmax, MAX_PLAYERS);
    for (int i = 0; i < n; i++) {
        LobbyIdentity id=net_lobby_identity(i);
        char name[128], label[176];
        game_display_name(name,sizeof name,id.name,cls[i],id.hardcore,id.honor);
        if (id.name[0]) snprintf(label,sizeof label,"%s (%s)",name,game_class_name(cls[i]));
        else snprintf(label,sizeof label,"%s",name);
        snprintf(t, sizeof t, tr("J%d  %s  nivel %d  (máquina %d)"), i + 1, label, lvl[i], own[i] + 1);
        lobby_text(212 + i * 22, text_w, t, 2, COL(k_col[i], 14));
    }
    fb_hline(x + 18, x + width - 19, 395, COL(R_GOLD, 7));
    if (host && s_eco_game) {
        lobby_text(405, text_w, "ECO DEL ODIO", FONT_EXOCET, COL(R_RED, 14));
        lobby_text(437, text_w, "La dificultad la da el nivel de los personajes", 1, COL(R_GRAY, 14));
        lobby_text(472, text_w, "A: empezar     B: cerrar", 1, COL(R_GRAY, 14));
    } else if (host) {
        static const char *const k_d[3] = { "NORMAL", "PESADILLA", "INFIERNO" };
        snprintf(t, sizeof t, "< %s >", tr(k_d[s_net_diff]));
        lobby_text(414, text_w, t, FONT_EXOCET, COL(R_GOLD, 15));
        lobby_text(472, text_w, "A: empezar     Izq. / der.: dificultad     B: cerrar", 1, COL(R_GRAY, 14));
    } else {
        lobby_text(420, text_w, "Esperando que el anfitrión empiece...", 2, COL(R_GRAY, 14));
        lobby_text(472, text_w, "B: salir", 1, COL(R_GRAY, 14));
    }
    if (s_note_ticks > 0) {
        fb_fill_rect(x + 12, 453, width - 24, 16, COL(R_STONE, 1));
        lobby_text(453, text_w, s_note, 1, COL(R_RED, 13));
    }
}

#ifdef D2_TOUCH
static void menu_render_inner(void);
void menu_render(void)
{
    int margin=touch_margin(), width=SCREEN_W;
    if (!margin) { menu_render_inner(); return; }
    g_screen_width-=2*margin;
    clip_reset();
    menu_render_inner();
    /* Expand rows backwards so the side controls never cover the selection. */
    for(int y=SCREEN_H-1;y>=0;--y){
        uint8_t *row=g_fb.px+y*width;
        memmove(row+margin,g_fb.px+y*SCREEN_W,SCREEN_W);
        memset(row,0,margin);
        memset(row+width-margin,0,margin);
    }
    g_screen_width=width;
    clip_reset();
}
static void menu_render_inner(void)
#else
void menu_render(void)
#endif
{
    clip_reset();
    fb_clear(0);
    switch (s_state) {
    case MS_MAIN:   draw_main(); break;
    case MS_STATS:
        draw_menu_background();
        game_stats_draw(s_stats_page);
        if (s_note_ticks>0) {
            fb_fill_rect(38,536,SCREEN_W-76,28,COL(R_GRAY,0));
            font_draw_centered(SCREEN_W/2,540,s_note,font_fit(s_note,2,SCREEN_W-88),COL(R_GOLD,15));
        }
        break;
    case MS_SLOTS:  draw_slots(); break;
    case MS_CLASS:  draw_class_choice(); break;
    case MS_NAME:   draw_character_name(); break;
    case MS_HARDCORE: draw_hardcore_warning(); break;
    case MS_DELETE: draw_delete(); break;
    case MS_CINEMA: draw_cinema(); break;
    case MS_DIFF:   draw_difficulty(); break;
    case MS_LANG:   draw_languages(); break;
    case MS_PLAY:   draw_play(); break;
    case MS_SEATS:  draw_seats(); break;
    case MS_NET:    draw_net(); break;
    case MS_FIND:   draw_find(); break;
    case MS_LOBBY:  draw_lobby(); break;
    case MS_CONTROLS:
        draw_menu_background();
        controls_draw();
        break;
    }
}
