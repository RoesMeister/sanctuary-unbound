#include "input.h"
#include "compat.h"
#include "video.h"
#include "lang.h"

#include <SDL.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const SDL_GameControllerButton k_mapping_buttons[INPUT_MAPPING_COUNT] = {
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK,
};
static const char *const k_mapping_names[INPUT_MAPPING_COUNT] = {
    "A", "B", "X", "Y", "L1", "R1", "L3", "R3", "Start", "Select",
};
/* SDL physical order: south, east, west, north. Confirm east, back south. */
#define FACTORY_MAPPING { 1, 0, 2, 3, 4, 5, 6, 7, 8, 9 }
static int s_mapping[INPUT_MAPPING_COUNT] = FACTORY_MAPPING;
void input_mapping_factory(int *mapping)
{
    static const int defaults[INPUT_MAPPING_COUNT] = FACTORY_MAPPING;
    memcpy(mapping, defaults, sizeof defaults);
}
static const int *s_player_mapping[MAX_LOCAL];
static int s_mapping_view = -1;
static char s_mapping_path[300];
static char s_positions_path[320];
static int s_mapping_style;
static const int *s_player_style[MAX_LOCAL];
static const int k_key_defaults[2][KEY_ACTION_COUNT] = {
    {
        SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_LSHIFT,
        SDL_SCANCODE_SPACE, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_F,
        SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4,
        SDL_SCANCODE_I, SDL_SCANCODE_T, SDL_SCANCODE_G, SDL_SCANCODE_TAB,
        SDL_SCANCODE_Q, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_C,
        SDL_SCANCODE_LCTRL, SDL_SCANCODE_Z, SDL_SCANCODE_CAPSLOCK, SDL_SCANCODE_X, SDL_SCANCODE_F10
    }, {
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RSHIFT,
        SDL_SCANCODE_RCTRL, SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_O,
        SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0,
        SDL_SCANCODE_P, SDL_SCANCODE_U, SDL_SCANCODE_H, SDL_SCANCODE_MINUS,
        SDL_SCANCODE_M, SDL_SCANCODE_DELETE, SDL_SCANCODE_N,
        SDL_SCANCODE_K, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_END
    }
};
static int s_keys[2][KEY_ACTION_COUNT];
static int s_capture_key;
static char s_keyboard_path[300];

static int key_allowed(int key)
{
    return key > SDL_SCANCODE_UNKNOWN && key < SDL_NUM_SCANCODES &&
           *SDL_GetScancodeName((SDL_Scancode)key) &&
           key != SDL_SCANCODE_ESCAPE && key != SDL_SCANCODE_F11 &&
           key != SDL_SCANCODE_RETURN && key != SDL_SCANCODE_KP_ENTER &&
           key != SDL_SCANCODE_LALT && key != SDL_SCANCODE_RALT &&
           key != SDL_SCANCODE_LGUI && key != SDL_SCANCODE_RGUI &&
           key != SDL_SCANCODE_VOLUMEUP && key != SDL_SCANCODE_VOLUMEDOWN &&
           key != SDL_SCANCODE_MUTE && key != SDL_SCANCODE_AUDIOMUTE;
}

static int keyboard_save(const int keys[2][KEY_ACTION_COUNT])
{
    if (!s_keyboard_path[0])
        return 0;
    char tmp[320];
    snprintf(tmp, sizeof tmp, "%s.tmp", s_keyboard_path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return 0;
    fputs("keyboard-map-v2\n", f);
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < KEY_ACTION_COUNT; i++)
            fprintf(f, "%d\n", keys[p][i]);
    int ok = !ferror(f);
    if (fclose(f) == 0 && ok && compat_replace(tmp, s_keyboard_path) == 0)
        return 1;
    remove(tmp);
    return 0;
}

static void keyboard_load(const char *save_dir)
{
    memcpy(s_keys, k_key_defaults, sizeof s_keys);
    s_keyboard_path[0] = 0;
    if (!save_dir || !*save_dir)
        return;
    snprintf(s_keyboard_path, sizeof s_keyboard_path, "%s/keyboard-map.txt", save_dir);
    FILE *f = fopen(s_keyboard_path, "r");
    if (!f)
        return;
    char header[32];
    int old = !fgets(header, sizeof header, f) || strncmp(header, "keyboard-map-v2", 15) != 0;
    if (old)
        rewind(f);
    int keys[2][KEY_ACTION_COUNT], seen[SDL_NUM_SCANCODES] = {0};
    int ok = 1;
    int count = old ? KEY_LIFE : KEY_ACTION_COUNT;
    for (int p = 0; p < 2 && ok; p++)
        for (int i = 0; i < count && ok; i++) {
            int key;
            ok = fscanf(f, "%d", &key) == 1 &&
                 ((i >= KEY_LIFE && key == 0) || (key_allowed(key) && !seen[key]));
            if (ok) {
                keys[p][i] = key;
                seen[key] = 1;
            }
        }
    fclose(f);
    if (ok && old)
        for (int p = 0; p < 2; p++)
            for (int i = KEY_LIFE; i < KEY_ACTION_COUNT; i++) {
                int key = k_key_defaults[p][i];
                keys[p][i] = seen[key] ? SDL_SCANCODE_UNKNOWN : key;
                seen[key] = 1;
            }
    if (ok)
        memcpy(s_keys, keys, sizeof s_keys);
}

int input_keyboard_assign(int player, int action, int key)
{
    if (!key_allowed(key) || (player == 0 && key == SDL_SCANCODE_RCTRL))
        return KEYMAP_RESERVED;
    if (s_keys[player][action] == key)
        return KEYMAP_OK;
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < KEY_ACTION_COUNT; i++)
            if (s_keys[p][i] == key)
                return KEYMAP_IN_USE;
    int keys[2][KEY_ACTION_COUNT];
    memcpy(keys, s_keys, sizeof keys);
    keys[player][action] = key;
    if (!keyboard_save(keys))
        return KEYMAP_SAVE_FAILED;
    memcpy(s_keys, keys, sizeof s_keys);
    return KEYMAP_OK;
}

int input_keyboard_reset(int player)
{
    int other = 1 - player;
    for (int i = 0; i < KEY_ACTION_COUNT; i++)
        for (int j = 0; j < KEY_ACTION_COUNT; j++)
            if (k_key_defaults[player][i] == s_keys[other][j])
                return KEYMAP_IN_USE;
    int keys[2][KEY_ACTION_COUNT];
    memcpy(keys, s_keys, sizeof keys);
    memcpy(keys[player], k_key_defaults[player], sizeof keys[player]);
    if (!keyboard_save(keys))
        return KEYMAP_SAVE_FAILED;
    memcpy(s_keys, keys, sizeof s_keys);
    return KEYMAP_OK;
}

int input_keyboard_capture(int enabled)
{
    if (enabled && s_capture_key)
        return 0;
    s_capture_key = enabled;
    return 1;
}

const char *input_keyboard_name(int player, int action)
{
    int key = s_keys[player][action];
    return key ? SDL_GetScancodeName((SDL_Scancode)key) : "-";
}

const char *input_keyboard_hint(int controller_action)
{
    static const int keys[] = { KEY_SKILL_A, KEY_BACK, KEY_DROP, KEY_SKILL_Y, KEY_LIFE, KEY_MAP,
                                KEY_SWITCH_SKILLS, KEY_SWAP_WEAPONS, KEY_INVENTORY, KEY_PAUSE };
    int player = input_mapping_view_keyboard() - 1;
    if (player >= 0 && keys[controller_action] >= 0)
        return input_keyboard_name(player, keys[controller_action]);
    return NULL;
}

static const int *mapping_for(int player)
{
    return player >= 0 && player < MAX_LOCAL && s_player_mapping[player] ? s_player_mapping[player] : s_mapping;
}

int input_mapping_default_style(void)
{
    return s_mapping_style;
}

void input_mapping_bind_style(int player, const int *style)
{
    s_player_style[player] = style;
}

int input_mapping_style(void)
{
    if (s_mapping_view >= 0 && s_mapping_view < MAX_LOCAL && s_player_style[s_mapping_view])
        return *s_player_style[s_mapping_view];
    return s_mapping_style;
}

const char *input_mapping_style_name(int style)
{
    static const char *const names[PAD_STYLE_COUNT] = { "Nintendo", "Xbox", "PlayStation" };
    return names[style >= 0 && style < PAD_STYLE_COUNT ? style : PAD_NINTENDO];
}

const char *input_face_name(int style, int physical)
{
    static const char *const symbols[] = { "✕", "○", "□", "△" };
    /* SDL face indices always represent south, east, west, north. */
    return style == PAD_PLAYSTATION ? symbols[physical] :
           k_mapping_names[physical ^ (style == PAD_NINTENDO && physical < 4)];
}

void input_mapping_default(int *out)
{
    memcpy(out, s_mapping, sizeof s_mapping);
}

int input_mapping_valid(const int *mapping)
{
    unsigned seen = 0;
    for (int i = 0; i < INPUT_MAPPING_COUNT; i++) {
        int physical = mapping[i];
        if (physical < 0 || physical >= INPUT_MAPPING_COUNT || (seen & (1u << physical)))
            return 0;
        seen |= 1u << physical;
    }
    return 1;
}

void input_mapping_bind(int player, const int *mapping)
{
    s_player_mapping[player] = mapping;
}

static int s_stickless;
static const int *s_player_stickless[MAX_LOCAL];

void input_stickless_bind(int player, const int *enabled)
{
    s_player_stickless[player] = enabled;
}

static int stickless_for(int player)
{
    return player >= 0 && player < MAX_LOCAL && s_player_stickless[player] ?
           *s_player_stickless[player] : s_stickless;
}

int input_stickless(void)
{
    return stickless_for(s_mapping_view);
}

int input_stickless_default(void)
{
    return s_stickless;
}

void input_mapping_clear_bindings(void)
{
    memset(s_player_mapping, 0, sizeof s_player_mapping);
    memset(s_player_style, 0, sizeof s_player_style);
    memset(s_player_stickless, 0, sizeof s_player_stickless);
    s_mapping_view = -1;
}

void input_mapping_view(int player)
{
    s_mapping_view = player;
}

static void save_mapping(void)
{
    if (!s_mapping_path[0])
        return;
    char tmp[320];
    snprintf(tmp, sizeof tmp, "%s.tmp", s_mapping_path);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    for (int i = 0; i < INPUT_MAPPING_COUNT; i++)
        fprintf(f, "%d\n", s_mapping[i]);
    fprintf(f, "%d\n%d\n%d\n", s_mapping_style, s_stickless, INPUT_MAPPING_VERSION);
    int ok = !ferror(f);
    if (fclose(f) == 0 && ok && compat_replace(tmp, s_mapping_path) == 0)
        return;
    remove(tmp);
}

const char *input_stick_mode_name(int mode)
{
    return mode == PAD_SINGLE_STICK ? "Single Stick" :
           mode == PAD_STICKLESS ? "Stickless" : "Dual Stick";
}

void input_stickless_set_default(int mode)
{
    s_stickless = mode >= 0 && mode < PAD_STICK_MODE_COUNT ? mode : PAD_DUAL_STICK;
    save_mapping();
}

void input_mapping_upgrade(int *mapping, int style, int version)
{
    /* Only replace a known old default. Never reset a custom layout on style changes. */
    if (version >= INPUT_MAPPING_VERSION)
        return;
    int legacy_swap = version < 2 && style == PAD_XBOX;
    int swap_ab = legacy_swap || (version == 2 && style == PAD_NINTENDO);
    for (int i = 0; i < 4; i++)
        if (mapping[i] != (i ^ (i < 2 ? swap_ab : legacy_swap)))
            return;
    int defaults[INPUT_MAPPING_COUNT];
    input_mapping_factory(defaults);
    memcpy(mapping, defaults, 4 * sizeof *mapping);
}

void input_mapping_load(const char *save_dir)
{
    keyboard_load(save_dir);
    s_positions_path[0] = 0;
    if (save_dir && *save_dir)
        snprintf(s_positions_path, sizeof s_positions_path, "%s/controller-positions.txt", save_dir);
    s_stickless = 0;
    input_mapping_factory(s_mapping);
#if defined(_WIN32) || (defined(__linux__) && !defined(D2_PORTMASTER))
    s_mapping_style = PAD_XBOX;
#else
    s_mapping_style = PAD_NINTENDO;
#endif
    s_mapping_path[0] = '\0';
    if (!save_dir || !save_dir[0])
        return;
    snprintf(s_mapping_path, sizeof s_mapping_path, "%s/controller-map.txt", save_dir);
    FILE *f = fopen(s_mapping_path, "r");
    if (!f)
        return;
    int mapping[INPUT_MAPPING_COUNT], seen = 0;
    for (int i = 0; i < INPUT_MAPPING_COUNT; i++) {
        int physical;
        if (fscanf(f, "%d", &physical) != 1 || physical < 0 || physical >= INPUT_MAPPING_COUNT ||
            (seen & (1 << physical)))
            break;
        mapping[i] = physical;
        seen |= 1 << physical;
    }
    if (seen == (1 << INPUT_MAPPING_COUNT) - 1) {
        memcpy(s_mapping, mapping, sizeof mapping);
        int style;
        if (fscanf(f, "%d", &style) == 1 && style >= 0 && style < PAD_STYLE_COUNT)
            s_mapping_style = style;
        else if (mapping[0] == 1 && mapping[1] == 0 && mapping[2] == 3 && mapping[3] == 2)
            s_mapping_style = PAD_XBOX;
        int stickless;
        if (fscanf(f, "%d", &stickless) == 1 && stickless >= 0 && stickless < PAD_STICK_MODE_COUNT)
            s_stickless = stickless;
        int version = 0;
        if (fscanf(f, "%d", &version) != 1)
            version = 0;
        input_mapping_upgrade(s_mapping, s_mapping_style, version);
    }
    fclose(f);
}

void input_mapping_exchange(int *mapping, int action, int physical)
{
    if (action < 0 || action >= INPUT_MAPPING_COUNT || physical < 0 || physical >= INPUT_MAPPING_COUNT)
        return;
    for (int i = 0; i < INPUT_MAPPING_COUNT; i++)
        if (mapping[i] == physical) {
            mapping[i] = mapping[action];
            mapping[action] = physical;
            return;
        }
}

void input_mapping_swap(int action, int physical)
{
    input_mapping_exchange(s_mapping, action, physical);
    save_mapping();
}

void input_mapping_set_style(int style)
{
    s_mapping_style = style;
    save_mapping();
}

void input_mapping_save_primary(const int *mapping, int style, int mode)
{
    memcpy(s_mapping, mapping, sizeof s_mapping);
    s_mapping_style = style;
    s_stickless = mode;
    save_mapping();
}

void input_mapping_reset(void)
{
    input_mapping_factory(s_mapping);
    save_mapping();
}

const char *input_mapping_name(int action)
{
    int physical = input_mapping_physical_index(action);
    if (physical < 4)
        return input_face_name(input_mapping_style(), physical);
    int mode = input_stickless();
    if (mode == PAD_SINGLE_STICK && physical == 7)
        return "LT+Right";
    if (mode == PAD_STICKLESS) {
        if (physical == 4) return "LB+Down";
        if (physical == 6) return "LB+Left";
        if (physical == 7) return "LB+Right";
    }
    return k_mapping_names[physical];
}

int input_mapping_physical_index(int action)
{
    return mapping_for(s_mapping_view)[action];
}

static int mapping_index(int button)
{
    for (int i = 0; i < INPUT_MAPPING_COUNT; i++)
        if (k_mapping_buttons[i] == button)
            return i;
    return -1;
}

int input_mapping_shoulder(int button)
{
    if (button == mapping_index(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) + 1)
        return -1;
    if (button == mapping_index(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) + 1)
        return 1;
    return 0;
}

static SDL_GameControllerButton mapping_physical(int player, SDL_GameControllerButton logical)
{
    int index = mapping_index(logical);
    return index >= 0 ? k_mapping_buttons[mapping_for(player)[index]] : logical;
}

#define MAX_PADS   16    /* hay joysticks baratos que se presentan como dos */
#define DEADZONE   0.25f
#define MENU_STICK 0.6f
#define LOG_LINES  300   /* renglones de diagnóstico de los controles en el log del juego */
#define GRACE_MS   500   /* lo que llega apenas se conecta también cuenta como "ya apretado" */
#define CENTER_MAX 0.5f  /* la palanca que descansa corrida hasta esto (las de ADC baratas): ese lugar es su medio */
#define CALM_MS    400   /* el stick cuenta recién después de estar quieto esto (uno que flota nunca lo está) */
#define STEADY     0.08f /* quieto: lo que varía es menos que esto */
#define MIRROR_MS  40    /* lo mismo en dos joysticks iguales en menos de esto: es un solo control visto dos veces */
#define CODE_STICK SDL_CONTROLLER_BUTTON_MAX /* (en last_ms: las direcciones del stick, después de los botones) */

/* Lo que se mira en cada tick (no por eventos) */
enum { ARM_STICK = 1, ARM_DPAD = 2, ARM_RT = 4, ARM_RB = 8, ARM_ALL = 15 };

/* Un joystick conectado. Recién maneja a un jugador cuando se lo usa de
   verdad: el primero que se usa es el jugador 1 y el segundo, el 2. Lo que
   ya estaba apretado al conectarlo no cuenta hasta que se suelta, así el
   "fantasma" de un joystick que se ve como dos (con un botón siempre
   apretado) nunca se queda con un jugador. */
typedef struct {
    SDL_GameController *pad;
    unsigned exit_buttons;
    int   player; /* -1: todavía no se usó */
    int   armed;  /* ARM_*: lo que ya se vio suelto */
    Uint8 held[SDL_CONTROLLER_BUTTON_MAX]; /* apretados al conectar: no cuentan hasta soltarlos */
    int   stuck;  /* tenía algo apretado al conectar */
    Uint32 opened_at;
    int loot_trigger;
    int   stick_dir, stick_x, ltrigger; /* para navegar menús y el gatillo de la poción */
    int   axis_on[SDL_CONTROLLER_AXIS_MAX]; /* para anotar en el log solo cuando cruza la mitad */
    float neutral_x, neutral_y;
    float cx, cy;       /* el medio del stick izquierdo: donde descansa (las palancas baratas no dan 0) */
    float sx, sy;       /* dónde empezó a estar quieto (hasta que cuenta) */
    Uint32 calm_since;  /* desde cuándo está quieto */
    char  guid[64];
    unsigned face_swap; /* device wiring only, independent of player labels */
    int   mirror;       /* repite lo que hace otro joystick igual: es el mismo control visto dos veces */
    int   solo;         /* apretó algo que el otro no (dos veces seguidas: era otro control de verdad) */
    int   pend_code;    /* (el último que apretó siendo eco, para ver si el otro lo repite) */
    Uint32 pend_ms;
    Uint32 roster_press_ms;
    int roster_press_button;
    Uint32 last_ms[SDL_CONTROLLER_BUTTON_MAX + 4]; /* cuándo apretó cada botón y cada dirección del stick */
} Pad;

static Pad   s_pads[MAX_PADS];
static Uint32 s_fake_clock; /* D2_FAKE_PAD: un reloj de 40 ms por tick (las pruebas sin ventana no van en tiempo real) */

static Uint32 now_ms(void)
{
    return s_fake_clock ? s_fake_clock : SDL_GetTicks();
}
static int s_input_unfocused;
static Uint8 s_key_blocked[SDL_NUM_SCANCODES]; /* teclas apretadas desde antes de arrancar */
static int   s_keys_checked;
static int   s_log_left = LOG_LINES;

/* Diagnóstico de los controles en el log (d2port.log en Batocera): qué se
   conectó, cómo está mapeado y lo que se aprieta, hasta LOG_LINES renglones */
static void input_log(const char *fmt, ...)
{
    if (s_log_left <= 0)
        return;
    if (--s_log_left == 0) {
        SDL_Log("control: (further input messages suppressed)");
        return;
    }
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    SDL_Log("control: %s", text);
}

static int pad_index(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_PADS; i++)
        if (s_pads[i].pad && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pads[i].pad)) == id)
            return i;
    return -1;
}

static float axis(SDL_GameController *pad, SDL_GameControllerAxis a)
{
    float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f;
    return v < -1.0f ? -1.0f : v;
}

/* Un eje del stick izquierdo desde su medio (cx, cy), estirado para que todo el recorrido siga dando -1..1 */
static float centered(const Pad *pd, int ax, float v)
{
    float c = ax == SDL_CONTROLLER_AXIS_LEFTX ? pd->cx : ax == SDL_CONTROLLER_AXIS_LEFTY ? pd->cy : 0.0f;
    float s = v >= c ? (v - c) / (1.0f - c) : (v - c) / (1.0f + c);
    return s < -1.0f ? -1.0f : s > 1.0f ? 1.0f : s;
}

static float stick(const Pad *pd, SDL_GameControllerAxis a)
{
    return centered(pd, a, axis(pd->pad, a));
}

/* Qué tiene "apretado" el joystick en este momento (en bits ARM_*) */
static int pad_active(const Pad *pd)
{
    SDL_GameController *pad = pd->pad;
    int a = 0;
    float ax = stick(pd, SDL_CONTROLLER_AXIS_LEFTX), ay = stick(pd, SDL_CONTROLLER_AXIS_LEFTY);
    if (sqrtf(ax * ax + ay * ay) > DEADZONE)
        a |= ARM_STICK;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) ||
        SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) ||
        SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) ||
        SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN))
        a |= ARM_DPAD;
    if (axis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 0.5f)
        a |= ARM_RT;
    if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))
        a |= ARM_RB;
    return a;
}

static const char *arm_name(int bit)
{
    return bit == ARM_STICK ? tr("el stick izquierdo")
         : bit == ARM_DPAD  ? tr("la cruceta")
         : bit == ARM_RT    ? tr("el gatillo derecho")
                            : tr("el botón R1");
}

static const char *button_name(int b)
{
    const char *s = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b);
    return s ? s : "?";
}

/* ¿Es un eco? El mismo control visto dos veces (pasa con algunos joysticks y consolas): dos joysticks del mismo
   modelo (GUID) que hacen lo mismo (code: un botón o una dirección del stick) con menos de MIRROR_MS. De los dos, el
   eco es el que no maneja a nadie (o el de después): no se une ni cuenta. Si después hace algo solo dos veces, era
   otro control. Devuelve 1 si lo de ahora se ignora. */
enum { ROSTER_LEGACY = -2, ROSTER_LOCKED = -1 };
static int s_roster_target = ROSTER_LEGACY;

static int mirror_check(int i, int code)
{
    Pad *pd = &s_pads[i];
    Uint32 now = now_ms();
    pd->last_ms[code] = now;
    for (int k = 0; k < MAX_PADS; k++) {
        Pad *o = &s_pads[k];
        if (k == i || !o->pad || strcmp(o->guid, pd->guid) != 0 || !o->last_ms[code] || now - o->last_ms[code] > MIRROR_MS)
            continue;
        /* Two separately claimed seats can press the same button at once.
           Keep filtering duplicate devices during join, before assignment. */
        if (s_roster_target != ROSTER_LEGACY && pd->player >= 0 && o->player >= 0 &&
            pd->player != o->player)
            continue;
        /* (el eco: el que no maneja a nadie; si los dos o ninguno, el de jugador más alto o el de después) */
        Pad *echo;
        if ((pd->player >= 0) != (o->player >= 0))
            echo = pd->player >= 0 ? o : pd;
        else if (pd->player >= 0)
            echo = pd->player > o->player ? pd : o;
        else
            echo = k < i ? pd : o;
        if (!echo->mirror) {
            echo->mirror = 1;
            input_log("joystick %d duplicates joystick %d, ignoring duplicate input",
                      (int)(echo - s_pads) + 1, (int)((echo == pd ? o : pd) - s_pads) + 1);
            if (echo->player >= 0) {
                input_log("joystick %d disconnected from player %d", (int)(echo - s_pads) + 1, echo->player + 1);
                echo->player = -1;
            }
        }
        echo->solo = 0;
        return echo == pd;
    }
    if (pd->mirror) { /* (lo apretó solo: se mira al final de la lectura si el otro lo repite) */
        pd->pend_code = code;
        pd->pend_ms = now;
        return 1;
    }
    return 0;
}

/* Al final de cada lectura: el eco que apretó algo que el otro no repitió en MIRROR_MS (dos veces) era otro control */
static void mirror_settle(void)
{
    Uint32 now = now_ms();
    for (int i = 0; i < MAX_PADS; i++) {
        Pad *pd = &s_pads[i];
        if (!pd->pad || !pd->mirror || !pd->pend_ms || now - pd->pend_ms <= MIRROR_MS)
            continue;
        int twin = 0;
        for (int k = 0; k < MAX_PADS; k++) {
            const Pad *o = &s_pads[k];
            Uint32 t = o->last_ms[pd->pend_code];
            twin |= k != i && o->pad && strcmp(o->guid, pd->guid) == 0 && t &&
                    (t > pd->pend_ms ? t - pd->pend_ms : pd->pend_ms - t) <= MIRROR_MS;
        }
        pd->pend_ms = 0;
        pd->solo = twin ? 0 : pd->solo + 1;
        if (pd->solo >= 2) {
            pd->mirror = 0;
            pd->solo = 0;
            input_log("joystick %d received independent input, treating as a separate controller", i + 1);
        }
    }
}

/* Se usó de verdad: si no manejaba a nadie, toma el primer jugador libre */
static int s_roster_in_game;
/* Automatic keyboard fallback can yield to a controller that enumerates late. */
enum { KEYBOARD_OFF, KEYBOARD_FALLBACK, KEYBOARD_JOINED };
static int s_keyboard_joined;
static int s_keyboard_owner[2] = { -1, -1 };
static int s_solo_keyboard;
static int s_name_input;
static char s_roster_device[MAX_LOCAL][160];

void input_roster_reset(void)
{
    s_roster_target = ROSTER_LEGACY;
    s_roster_in_game = 0;
    s_capture_key = 0;
    s_keyboard_joined = 0;
    s_keyboard_owner[0] = s_keyboard_owner[1] = -1;
    s_solo_keyboard = 0;
    memset(s_roster_device, 0, sizeof s_roster_device);
    for (int i = 0; i < MAX_PADS; i++)
        s_pads[i].roster_press_ms = 0;
}

void input_roster_begin(void)
{
    input_roster_reset();
    for (int i = 0; i < MAX_PADS; i++)
        s_pads[i].player = -1;
    s_roster_target = 0;
}

static void roster_button(Pad *pad, int button);

void input_roster_auto_single(void)
{
    s_solo_keyboard = 1;
    if (input_num_pads() > 1)
        return;
    if (input_num_pads() == 0) {
        s_keyboard_joined = KEYBOARD_FALLBACK;
        s_keyboard_owner[0] = 0;
        s_roster_target = ROSTER_LOCKED;
        return;
    }
    for (int i = 0; i < MAX_PADS; i++) {
        Pad *pad = &s_pads[i];
        if (pad->pad && !pad->mirror && !pad->stuck) {
            roster_button(pad, SDL_CONTROLLER_BUTTON_A);
            return;
        }
    }
}

void input_roster_wait(int player)
{
    s_roster_target = player < 0 || input_roster_ready(player) ? ROSTER_LOCKED : player;
}

void input_roster_enter_game(void)
{
    s_roster_in_game = 1;
    if (s_roster_target != ROSTER_LEGACY)
        input_roster_wait(-1);
    for (int i = 0; i < MAX_PADS; i++)
        s_pads[i].roster_press_ms = 0;
}

int input_roster_accepts_gameplay(int player)
{
    return s_roster_target == ROSTER_LEGACY || input_roster_ready(player);
}

void input_roster_solo_layout(int enabled)
{
    s_solo_keyboard = enabled;
}

int input_roster_ready(int player)
{
    if (input_roster_keyboard(player))
        return 1;
    for (int i = 0; i < MAX_PADS; i++)
        if (s_pads[i].pad && !s_pads[i].mirror && s_pads[i].player == player)
            return 1;
    return 0;
}

int input_roster_missing(int player)
{
    return s_roster_target != ROSTER_LEGACY && s_roster_device[player][0] &&
           !input_roster_ready(player);
}

void input_roster_release(int player)
{
    for (int layout = 0; layout < 2; layout++)
        if (s_keyboard_owner[layout] == player) {
            s_keyboard_owner[layout] = -1;
            if (layout == 0)
                s_keyboard_joined = KEYBOARD_OFF;
        }
    s_roster_device[player][0] = 0;
    for (int i = 0; i < MAX_PADS; i++)
        if (s_pads[i].player == player) {
            s_pads[i].player = -1;
            s_pads[i].roster_press_ms = 0;
        }
    input_roster_wait(player);
}

void input_roster_remove(int player)
{
    input_roster_release(player);
    for (int layout = 0; layout < 2; layout++)
        if (s_keyboard_owner[layout] > player)
            s_keyboard_owner[layout]--;
    for (int i = 0; i < MAX_PADS; i++)
        if (s_pads[i].player > player)
            s_pads[i].player--;
    for (int i = player; i + 1 < MAX_LOCAL; i++)
        memcpy(s_roster_device[i], s_roster_device[i + 1], sizeof s_roster_device[i]);
    s_roster_device[MAX_LOCAL - 1][0] = 0;
    s_roster_target = ROSTER_LOCKED;
}

/* Reconnect a known model where it identifies one missing seat. Start lets
   a replacement fill the next missing seat when the old pad is unavailable. */
static void roster_button(Pad *pad, int button)
{
    char device[sizeof s_roster_device[0]];
    const char *serial = SDL_GameControllerGetSerial(pad->pad);
    snprintf(device, sizeof device, "%s:%s", pad->guid, serial ? serial : "");
    int match = -1, missing = -1, matches = 0;
    for (int p = 0; p < MAX_LOCAL; p++) {
        if (!input_roster_missing(p))
            continue;
        if (missing < 0)
            missing = p;
        if (!strcmp(s_roster_device[p], device)) {
            match = p;
            matches++;
        }
    }
    int player = matches == 1 ? match : button == SDL_CONTROLLER_BUTTON_START ? missing : -1;
    if (player < 0 && !s_roster_in_game && s_keyboard_joined == KEYBOARD_FALLBACK) {
        s_keyboard_joined = KEYBOARD_OFF;
        s_keyboard_owner[0] = -1;
        player = 0;
    }
    if (player < 0)
        player = s_roster_target;
    if (player < 0)
        return;
    pad->player = player;
    strcpy(s_roster_device[player], device);
    input_log("controller %s assigned to local player %d", SDL_GameControllerName(pad->pad), player + 1);
    if (s_roster_target == player)
        s_roster_target = ROSTER_LOCKED;
}

/* Windows can expose one controller through two input paths with different
   GUIDs. Wait for the matching event before giving another seat to that press. */
static void roster_settle(void)
{
    Uint32 now = now_ms();
    for (int i = 0; i < MAX_PADS; i++) {
        Pad *pad = &s_pads[i];
        Uint32 pressed = pad->roster_press_ms;
        if (!pad->pad || !pressed || now - pressed <= MIRROR_MS)
            continue;
        pad->roster_press_ms = 0;
        if (pad->player >= 0 || pad->mirror || s_roster_target == ROSTER_LEGACY)
            continue;
        int button = pad->roster_press_button;
        int duplicate = 0;
        for (int j = 0; j < MAX_PADS; j++) {
            const Pad *other = &s_pads[j];
            Uint32 other_press = other->last_ms[button];
            if (j != i && other->pad && other->player >= 0 && !other->mirror && other_press &&
                (other_press - pressed <= MIRROR_MS || pressed - other_press <= MIRROR_MS)) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            input_log("controller %d repeated the same join press as an assigned controller", i + 1);
        } else {
            roster_button(pad, button);
        }
    }
}

static void join(int i)
{
    Pad *pd = &s_pads[i];
    if (s_roster_target != ROSTER_LEGACY || pd->player >= 0 || pd->mirror)
        return;
    for (int p = 0; p < MAX_LOCAL; p++) {
        int taken = 0;
        for (int k = 0; k < MAX_PADS; k++)
            taken |= s_pads[k].pad && s_pads[k].player == p;
        if (!taken) {
            pd->player = p;
            input_log("joystick %d (%s) controls player %d", i + 1, SDL_GameControllerName(pd->pad), p + 1);
            return;
        }
    }
}

/* Some firmwares map by printed letter. Optional per-device calibration:
   GUID followed by raw joystick indices for south, east, west, north.
   Only accept complete A/B and X/Y pairs. Recheck SDL bindings on reconnect. */
static unsigned face_wiring(SDL_GameController *pad, const char *guid)
{
    FILE *f = s_positions_path[0] ? fopen(s_positions_path, "r") : NULL;
    char line[160], id[64];
    int raw[4], found = 0;
#ifdef D2_PORTMASTER
    /* RG353M retrogame_joypad. Match the measured device only. An explicit
       calibration below wins, and corrected SDL mappings require no swap. */
    const char *name=SDL_GameControllerName(pad);
    if (!strcmp(guid,"19009b4d4b4800000111000000010000") && name && !strcmp(name,"retrogame_joypad")) {
        raw[0]=0; raw[1]=1; raw[2]=3; raw[3]=2;
        found=1;
    }
#endif
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "%63s %d %d %d %d", id, raw, raw+1, raw+2, raw+3) == 5 && !strcmp(id, guid)) {
            found = 1;
            break;
        }
    if (f) fclose(f);
    if (!found) return 0;
    unsigned swaps = 0;
    for (int i = 0; i < 4; i++) {
        SDL_GameControllerButtonBind b = SDL_GameControllerGetBindForButton(pad, k_mapping_buttons[i]);
        if (b.bindType != SDL_CONTROLLER_BINDTYPE_BUTTON) return 0;
        for (int j = 0; j < i; j++) if (raw[j] == raw[i]) return 0;
        if (b.value.button == raw[i ^ 1]) swaps |= 1u << i;
        else if (b.value.button != raw[i]) return 0;
    }
    return swaps == 3 || swaps == 12 || swaps == 15 ? swaps : 0;
}

/* The same permutation converts presses to positions and positions to held buttons. */
static int face_position(const Pad *pad, int button)
{
    if (button >= 0 && button < 4 && (pad->face_swap & (1u << button))) return button ^ 1;
    return button;
}

static void open_pad(int device_index)
{
    char guid[64];
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(device_index), guid, sizeof guid);
    if (!SDL_IsGameController(device_index)) {
        input_log("ignoring \"%s\" (no controller mapping; guid %s)", SDL_JoystickNameForIndex(device_index), guid);
        return;
    }
    if (pad_index(SDL_JoystickGetDeviceInstanceID(device_index)) >= 0)
        return; /* ya abierto */
    int i = 0;
    while (i < MAX_PADS && s_pads[i].pad)
        i++;
    if (i == MAX_PADS)
        return;
    SDL_GameController *pad = SDL_GameControllerOpen(device_index);
    if (!pad) {
        input_log("controller %d open failed: %s", device_index, SDL_GetError());
        return;
    }
    Pad *pd = &s_pads[i];
    memset(pd, 0, sizeof *pd);
    pd->pad = pad;
    pd->face_swap = face_wiring(pad, guid);
    if (pd->face_swap) input_log("joystick %d: corrected face wiring %u", i + 1, pd->face_swap);
    pd->player = -1;
    pd->opened_at = now_ms();
    snprintf(pd->guid, sizeof pd->guid, "%s", guid);
    SDL_Log("joystick %d: %s", i + 1, SDL_GameControllerName(pad));
    char *map = SDL_GameControllerMapping(pad);
    input_log("joystick %d: guid %s, mapping %s", i + 1, guid, map ? map : "-");
    SDL_free(map);
    for (int k = 0; k < MAX_PADS; k++) {
        char other[64];
        if (k == i || !s_pads[k].pad)
            continue;
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(SDL_GameControllerGetJoystick(s_pads[k].pad)), other, sizeof other);
        if (strcmp(other, guid) == 0)
            input_log("joystick %d: same model as joystick %d (possible duplicate)", i + 1, k + 1);
    }

    /* Cómo está al conectarlo */
    char axes[256] = "";
    size_t n = 0;
    for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX && n < sizeof axes; a++) {
        Sint16 v = SDL_GameControllerGetAxis(pad, (SDL_GameControllerAxis)a);
        const char *name = SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)a);
        n += (size_t)snprintf(axes + n, sizeof axes - n, " %s=%.2f", name ? name : "?", v / 32767.0f);
        pd->axis_on[a] = v > 16000 || v < -16000;
    }
    input_log("joystick %d: axes at connection:%s", i + 1, axes);
    for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
        if (SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)b)) {
            pd->held[b] = 1;
            pd->stuck = 1;
            input_log("joystick %d: \"%s\" held at connection, ignored until released", i + 1,
                      button_name(b));
        }
    /* (el stick no: cuenta cuando queda quieto, y donde quedó es su medio; corrido no es un "trabado": las
       palancas de ADC de las portátiles no descansan en 0) */
    int active = pad_active(pd);
    pd->armed = ARM_ALL & ~active & ~ARM_STICK;
    for (int bit = ARM_DPAD; bit <= ARM_RB; bit <<= 1)
        if (active & bit) {
            pd->stuck = 1;
            input_log("joystick %d: %s active at connection, ignored until released", i + 1, arm_name(bit));
        }
    if (active & ARM_STICK)
        input_log("joystick %d: stick off center at connection (%.2f, %.2f), waiting for it to settle", i + 1,
                  axis(pad, SDL_CONTROLLER_AXIS_LEFTX), axis(pad, SDL_CONTROLLER_AXIS_LEFTY));
    pd->ltrigger = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
}

static void close_pad(SDL_JoystickID id)
{
    int i = pad_index(id);
    if (i < 0)
        return;
    input_log("joystick %d: disconnected", i + 1);
    SDL_GameControllerClose(s_pads[i].pad);
    memset(&s_pads[i], 0, sizeof s_pads[i]);
    s_pads[i].player = -1;
}

/* Los joysticks que se pueden usar: no cuenta el "fantasma" que se conectó
   con algo trabado y nunca se usó */
int input_num_pads(void)
{
    int n = 0;
    for (int i = 0; i < MAX_PADS; i++)
        n += s_pads[i].pad && !s_pads[i].mirror && (!s_pads[i].stuck || s_pads[i].player >= 0);
    return n;
}

void input_shutdown(void)
{
    for (int i = 0; i < MAX_PADS; i++) {
        if (s_pads[i].pad)
            SDL_GameControllerClose(s_pads[i].pad);
        memset(&s_pads[i], 0, sizeof s_pads[i]);
        s_pads[i].player = -1;
    }
}

int input_roster_keyboard(int player)
{
    if (player < 0)
        return 0;
    for (int layout = 0; layout < 2; layout++)
        if (s_keyboard_owner[layout] == player)
            return layout + 1;
    return 0;
}

int input_shared_keyboard(void)
{
    return s_keyboard_owner[0] >= 0 && s_keyboard_owner[1] >= 0;
}

int input_mapping_view_keyboard(void)
{
#ifdef D2_TOUCH
    if (!input_num_pads()) return 0;
#endif
    return input_roster_keyboard(s_mapping_view);
}

static int keyboard_input_seat(int layout)
{
    /* Steam can send Enter and arrows on different keyboard layouts. */
    if (s_solo_keyboard && !input_roster_ready(1))
        return 0;
    return s_roster_target == ROSTER_LEGACY ? layout : s_keyboard_owner[layout];
}

void input_name_entry(int enabled)
{
    s_name_input = enabled;
#ifdef D2_TOUCH
    if (enabled && input_num_pads()) return; /* Keep the on-screen gamepad name grid unobstructed. */
#endif
    if (enabled)
        SDL_StartTextInput();
    else
        SDL_StopTextInput();
}

void input_clear_events(InputState *in)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        PlayerInput *p = &in->player[i];
        p->action = p->potion_life = p->potion_mana = p->potion_stamina = p->inventory = 0;
        p->swap_skills &= SKILL_SWITCH_HELD;
        p->nav_up = p->nav_down = p->nav_left = p->nav_right = p->drop = p->back = 0;
        p->button[0] = p->button[1] = p->button[2] = p->button[3] = p->skill_tree = p->stats_page = 0;
        in->guide_tab[i] = 0;
        in->panel_left[i] = in->panel_right[i] = 0;
        p->belt = p->automap = p->chat = p->loot_cycle = p->swap_weapons = 0;
    }
    in->menu_up = in->menu_down = in->menu_left = in->menu_right = in->menu_back = in->menu_delete = 0;
    in->confirm = in->start = in->escape = in->any_press = 0;
    in->local_pause_requests = 0;
    in->mapping_button = 0;
    in->mouse_pressed = 0;
    in->mouse_right_pressed = in->mouse_wheel = 0;
    in->key_pressed = 0;
    memset(in->player_mapping_button, 0, sizeof in->player_mapping_button);
    in->cinema_press = 0;
    in->name_text[0] = 0;
    in->name_accept = in->name_erase = in->name_click = 0;
    in->name_dx = in->name_dy = 0;
}

static void on_key(InputState *in, const SDL_KeyboardEvent *k)
{
    if (k->keysym.scancode <= SDL_SCANCODE_UNKNOWN || k->keysym.scancode >= SDL_NUM_SCANCODES)
        return;
    if (!k->repeat)
        input_log("key %s%s", SDL_GetScancodeName(k->keysym.scancode),
                  s_key_blocked[k->keysym.scancode] ? " (held at startup, ignored)" : "");
    if (s_key_blocked[k->keysym.scancode])
        return;
    if (!k->repeat)
        in->key_pressed = k->keysym.scancode;
    if (s_capture_key)
        return;
    /* F11 o Alt+Enter: pantalla completa o ventana (en la PC) */
    if (k->keysym.sym == SDLK_F11 || ((k->keysym.sym == SDLK_RETURN || k->keysym.sym == SDLK_KP_ENTER) && (k->keysym.mod & KMOD_ALT))) {
        if (!k->repeat)
            video_toggle_fullscreen();
        return;
    }
    if (s_name_input) {
        if (k->keysym.scancode == SDL_SCANCODE_LEFT || k->keysym.scancode == SDL_SCANCODE_RIGHT)
            in->name_dx = k->keysym.scancode == SDL_SCANCODE_LEFT ? -1 : 1;
        else if (k->keysym.scancode == SDL_SCANCODE_UP || k->keysym.scancode == SDL_SCANCODE_DOWN)
            in->name_dy = k->keysym.scancode == SDL_SCANCODE_UP ? -1 : 1;
        else if (k->keysym.sym == SDLK_BACKSPACE)
            in->name_erase = 1;
        else if (k->keysym.scancode == SDL_SCANCODE_RETURN || k->keysym.scancode == SDL_SCANCODE_KP_ENTER)
            in->name_accept = !k->repeat;
        else if (k->keysym.scancode == SDL_SCANCODE_ESCAPE)
            in->escape = 1;
        return;
    }
    SDL_Scancode key = k->keysym.scancode;
    if (!k->repeat && key == SDL_SCANCODE_ESCAPE) {
        if (!s_roster_in_game || s_roster_target == ROSTER_LEGACY ||
            s_keyboard_owner[0] >= 0 || s_keyboard_owner[1] >= 0)
            in->escape = 1;
        return;
    }
    if (!k->repeat && s_roster_target >= 0) {
        int layout = key == SDL_SCANCODE_RETURN ? 0 :
                     key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_RCTRL ? 1 : -1;
        if (layout >= 0 && s_keyboard_owner[layout] < 0) {
            s_keyboard_owner[layout] = s_roster_target;
            if (layout == 0)
                s_keyboard_joined = KEYBOARD_JOINED;
            s_roster_target = ROSTER_LOCKED;
            return;
        }
    }
    if (!k->repeat && key != SDL_SCANCODE_LALT && key != SDL_SCANCODE_RALT &&
        key != SDL_SCANCODE_LGUI && key != SDL_SCANCODE_RGUI && key != SDL_SCANCODE_LCTRL &&
        key != SDL_SCANCODE_RCTRL && key != SDL_SCANCODE_LSHIFT && key != SDL_SCANCODE_RSHIFT &&
        key != SDL_SCANCODE_TAB) {
        in->any_press = 1;
        if (key != SDL_SCANCODE_VOLUMEUP && key != SDL_SCANCODE_VOLUMEDOWN &&
            key != SDL_SCANCODE_MUTE && key != SDL_SCANCODE_AUDIOMUTE)
            in->cinema_press = 1;
    }

    /* Enter keys also provide a fixed way back into the menus. */
    if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) {
        int player = keyboard_input_seat(key == SDL_SCANCODE_KP_ENTER);
        if (player >= 0) {
            if (!k->repeat)
                in->confirm = in->player[player].action = in->player[player].button[0] = 1;
        }
        return;
    }

    for (int layout = 0; layout < 2; layout++) {
        int player = keyboard_input_seat(layout);
        if (player < 0)
            continue;
        int action = 0;
        while (action < KEY_ACTION_COUNT && s_keys[layout][action] != key)
            action++;
        if (action == KEY_ACTION_COUNT)
            continue;
        if (!layout && s_keyboard_joined == KEYBOARD_FALLBACK)
            s_keyboard_joined = KEYBOARD_JOINED;
        PlayerInput *p = &in->player[player];
        switch (action) {
        case KEY_UP:    in->menu_up = p->nav_up = 1;    return;
        case KEY_DOWN:  in->menu_down = p->nav_down = 1; return;
        case KEY_LEFT:  in->menu_left = p->nav_left = 1; return;
        case KEY_RIGHT: in->menu_right = p->nav_right = 1; return;
        default: break;
        }
        if (k->repeat)
            return;
        switch (action) {
        case KEY_SKILL_A: in->confirm = p->action = p->button[0] = 1; break;
        case KEY_SKILL_B: case KEY_SKILL_X: case KEY_SKILL_Y:
            p->button[action - KEY_SKILL_A] = 1; break;
        case KEY_BELT_1: case KEY_BELT_2: case KEY_BELT_3: case KEY_BELT_4:
            p->belt = action - KEY_BELT_1 + 1; break;
        case KEY_SKILL_TREE: p->skill_tree = 1; break;
        case KEY_STATS:     p->stats_page = 1; break;
        case KEY_INVENTORY: p->inventory = 1; break;
        case KEY_MAP:       in->guide_tab[player] = 1; p->automap = 1; break;
        case KEY_DROP:      p->drop = 1; break;
        case KEY_BACK:
            p->back = 1;
            if (!player)
                in->menu_back = 1;
            else
                in->menu_delete = 1;
            break;
        case KEY_CHAT: p->chat = 1; break;
        case KEY_LIFE: in->guide_tab[player] = -1; p->potion_life = 1; break;
        case KEY_MANA: in->guide_tab[player] = 1; p->potion_mana = 1; break;
        case KEY_SWITCH_SKILLS: p->swap_skills |= SKILL_SWITCH_PRESSED; break;
        case KEY_SWAP_WEAPONS: p->swap_weapons = 1; break;
        case KEY_PAUSE:
            in->start = 1;
            in->local_pause_requests |= 1u << player;
            break;
        default: break;
        }
        return;
    }
}

static int pad_button_held(const Pad *pad, SDL_GameControllerButton button)
{
    button = (SDL_GameControllerButton)face_position(pad, button);
    return SDL_GameControllerGetButton(pad->pad, button) && !pad->held[button];
}

static int action_button_held(const Pad *pad, SDL_GameControllerButton button)
{
    int mode = stickless_for(pad->player);
    if (mode == PAD_SINGLE_STICK && button == SDL_CONTROLLER_BUTTON_RIGHTSTICK)
        return pad_button_held(pad, button) ||
               (pad->ltrigger && pad_button_held(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    if (mode != PAD_STICKLESS)
        return pad_button_held(pad, button);
    int direction = button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER ? SDL_CONTROLLER_BUTTON_DPAD_DOWN :
                    button == SDL_CONTROLLER_BUTTON_LEFTSTICK ? SDL_CONTROLLER_BUTTON_DPAD_LEFT :
                    button == SDL_CONTROLLER_BUTTON_RIGHTSTICK ? SDL_CONTROLLER_BUTTON_DPAD_RIGHT : -1;
    if (direction < 0)
        return pad_button_held(pad, button);
    return !pad->ltrigger && pad_button_held(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) &&
           pad_button_held(pad, direction);
}

static void on_button(InputState *in, const SDL_ControllerButtonEvent *b, int down)
{
    int i = pad_index(b->which);
    if (i < 0 || b->button >= SDL_CONTROLLER_BUTTON_MAX)
        return;
    Pad *pd = &s_pads[i];
    if (!down) {
        if (pd->held[b->button]) {
            pd->held[b->button] = 0;
            input_log("joystick %d: \"%s\" released, input enabled", i + 1, button_name(b->button));
        }
        return;
    }
    if (pd->held[b->button])
        return; /* sigue trabado desde que se conectó */
    if (now_ms() - pd->opened_at < GRACE_MS) {
        pd->held[b->button] = 1;
        pd->stuck = 1;
        input_log("joystick %d: \"%s\" held immediately after connection, ignored until released", i + 1,
                  button_name(b->button));
        return;
    }
    if (mirror_check(i, b->button))
        return;
    input_log("joystick %d: button %s", i + 1, button_name(b->button));
    if (s_roster_target != ROSTER_LEGACY && pd->player < 0) {
        if (!pd->roster_press_ms && (!s_roster_in_game || b->button == SDL_CONTROLLER_BUTTON_START)) {
            pd->roster_press_button = b->button;
            pd->roster_press_ms = now_ms();
        }
        return;
    }
    join(i);
    PlayerInput *p = pd->player >= 0 ? &in->player[pd->player] : NULL;
    if (p && (b->button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || b->button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))
        in->guide_tab[pd->player] = b->button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER ? -1 : 1;
    int button = face_position(pd, b->button), mode = stickless_for(pd->player);
    int belt = button == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? 1 :
               button == SDL_CONTROLLER_BUTTON_DPAD_UP ? 2 :
               button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT ? 3 :
               button == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? 4 : 0;
    if (mode == PAD_SINGLE_STICK && pd->ltrigger) {
        if (belt == 2) {
            if (p) p->potion_mana = 1;
            return;
        }
        if (belt == 3)
            button = SDL_CONTROLLER_BUTTON_RIGHTSTICK;
    } else if (mode == PAD_STICKLESS) {
        if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER)
            return;
        if (belt && pd->ltrigger) {
            if (p) p->belt = belt;
            return;
        }
        if (belt && pad_button_held(pd, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) {
            if (belt == 2) {
                if (p) p->potion_mana = 1;
                return;
            }
            button = belt == 1 ? SDL_CONTROLLER_BUTTON_LEFTSTICK :
                     belt == 3 ? SDL_CONTROLLER_BUTTON_RIGHTSTICK : SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
        }
    }
    int logical = button, physical = mapping_index(button);
    if (physical >= 0) {
        in->mapping_button = physical + 1;
        if (pd->player >= 0)
            in->player_mapping_button[pd->player] = physical + 1;
        const int *mapping = mapping_for(pd->player);
        for (int action = 0; action < INPUT_MAPPING_COUNT; action++)
            if (mapping[action] == physical) {
                logical = k_mapping_buttons[action];
                break;
            }
    }
    /* Con Select apretado, Y y X van directo al árbol de habilidades y a los atributos */
    SDL_GameControllerButton inventory = mapping_physical(pd->player, SDL_CONTROLLER_BUTTON_START);
    int with_inventory = action_button_held(pd, inventory);

    switch (logical) {
    case SDL_CONTROLLER_BUTTON_A:
        in->confirm = 1;
        if (p) p->action = p->button[0] = 1;
        break;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        if (p) p->potion_life = 1;
        break;
    case SDL_CONTROLLER_BUTTON_Y:
        if (p && with_inventory)
            p->skill_tree = 1;
        else if (p)
            p->button[3] = 1;
        break;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK:
        if (p) p->swap_skills |= SKILL_SWITCH_PRESSED;
        break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: /* R1: el automapa */
        if (p) p->automap = 1;
        break;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
        if (p && with_inventory) {
            p->inventory = 0;
            p->chat = 1;
        } else if (p) {
            p->swap_weapons = 1;
        }
        break;
    case SDL_CONTROLLER_BUTTON_START:
        if (p && !action_button_held(pd, mapping_physical(pd->player, SDL_CONTROLLER_BUTTON_BACK)))
            p->inventory = 1;
        break;
    case SDL_CONTROLLER_BUTTON_BACK:
        if (with_inventory)
            in->quit = 1;
        else {
            in->start = 1;
            if (p)
                in->local_pause_requests |= 1u << pd->player;
        }
        break;
    case SDL_CONTROLLER_BUTTON_X:
        in->menu_delete = 1;
        if (p && with_inventory)
            p->stats_page = 1;
        else if (p)
            p->drop = p->button[2] = 1;
        break;
    case SDL_CONTROLLER_BUTTON_B:
        in->menu_back = 1;
        if (p) p->back = p->button[1] = 1;
        break;
    /* La cruceta: en los menús y paneles navega; en el juego toma la poción
       de esa casilla del cinturón (← 1, ↑ 2, → 3, ↓ 4) */
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
        in->menu_left = 1;
        if (p) { p->nav_left = 1; if (mode != PAD_STICKLESS) p->belt = 1; }
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
        in->menu_up = 1;
        if (p) { p->nav_up = 1; if (mode != PAD_STICKLESS) p->belt = 2; }
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        in->menu_right = 1;
        if (p) { p->nav_right = 1; if (mode != PAD_STICKLESS) p->belt = 3; }
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
        in->menu_down = 1;
        if (p) { p->nav_down = 1; if (mode != PAD_STICKLESS) p->belt = 4; }
        break;
    default:
        break;
    }
}

static void on_axis(InputState *in, const SDL_ControllerAxisEvent *a)
{
    int i = pad_index(a->which);
    if (i < 0 || a->axis >= SDL_CONTROLLER_AXIS_MAX)
        return;
    Pad *pd = &s_pads[i];
    int on = a->value > 16000 || a->value < -16000;
    if (on != pd->axis_on[a->axis]) {
        pd->axis_on[a->axis] = on;
        input_log("joystick %d: axis %s %s (%.2f)", i + 1,
                  SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)a->axis), on ? "pressed" : "released",
                  a->value / 32767.0f);
    }
    if (a->axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
        int pressed = a->value > 16000;
        if (pressed && !pd->ltrigger && now_ms() - pd->opened_at >= GRACE_MS && !mirror_check(i, CODE_STICK + 3)) {
            join(i);
            if (pd->player >= 0)
                in->panel_left[pd->player] = 1;
            if (pd->player >= 0 && stickless_for(pd->player) == PAD_DUAL_STICK)
                in->player[pd->player].potion_mana = 1;
        }
        pd->ltrigger = pressed;
        return;
    }
    if (a->axis != SDL_CONTROLLER_AXIS_LEFTX && a->axis != SDL_CONTROLLER_AXIS_LEFTY)
        return;
    if (stickless_for(pd->player) == PAD_STICKLESS)
        return;
    if (!(pd->armed & ARM_STICK))
        return; /* el stick todavía no volvió al centro */
    float v = centered(pd, a->axis, a->value / 32767.0f);
    int dir = v < -MENU_STICK ? -1 : v > MENU_STICK ? 1 : 0;
    int *last = a->axis == SDL_CONTROLLER_AXIS_LEFTX ? &pd->stick_x : &pd->stick_dir;
    if (dir == *last)
        return;
    *last = dir;
    if (s_roster_target != ROSTER_LEGACY && pd->player < 0)
        return;
    if (!dir || mirror_check(i, CODE_STICK + (a->axis == SDL_CONTROLLER_AXIS_LEFTX ? 0 : 1)))
        return;
    join(i);
    PlayerInput *p = pd->player >= 0 ? &in->player[pd->player] : NULL;
    if (a->axis == SDL_CONTROLLER_AXIS_LEFTX) {
        if (dir < 0) { in->menu_left = 1; if (p) p->nav_left = 1; }
        if (dir > 0) { in->menu_right = 1; if (p) p->nav_right = 1; }
    } else {
        if (dir < 0) { in->menu_up = 1; if (p) p->nav_up = 1; }
        if (dir > 0) { in->menu_down = 1; if (p) p->nav_down = 1; }
    }
}

int input_any(const InputState *in)
{
    if (in->confirm || in->start || in->escape || in->menu_up || in->menu_down || in->menu_left || in->menu_right ||
        in->menu_back || in->menu_delete || in->mouse_down)
        return 1;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        const PlayerInput *p = &in->player[i];
        if (p->move_x != 0.0f || p->move_y != 0.0f || p->sprint || p->action || p->inventory || p->skill_tree || p->stats_page ||
            p->potion_life || p->potion_mana || p->potion_stamina || (p->swap_skills & SKILL_SWITCH_PRESSED) ||
            p->belt || p->automap || p->chat || p->drop || p->back ||
            p->button[0] || p->button[1] || p->button[2] || p->button[3])
            return 1;
    }
    return 0;
}

/* ---- D2_FAKE_PAD (pruebas): joysticks virtuales de SDL con los problemas de las portátiles ----
   Uno por ';', con "clave=valor" separados por ',':
     lx=, ly=   donde descansa el stick (-1..1; una palanca de ADC sin calibrar, como las Anbernic H700: ly=0.35)
     noise=     cuánto tiembla al azar en cada tick
     float=1    sin palanca: el eje Y salta al azar por todo el recorrido (un ADC suelto)
     mirror=1   el mismo control visto dos veces (dos joysticks iguales que hacen lo mismo)
     push=T1-T2 entre esos ticks, el stick abajo de verdad
     a=T        el botón A en el tick T (down=T: la cruceta abajo)
     stuck=1    la cruceta abajo apretada desde que se conecta
     at=T       se conecta en el tick T
     off=T      se desconecta en el tick T
   Los tiempos (lo apretado al conectar, el eco) van con un reloj de 40 ms por tick. */
#if SDL_VERSION_ATLEAST(2, 24, 0)
#define FAKE_MAX 4
typedef struct {
    float lx, ly, noise, fly;
    int   floating, mirror, push0, push1, a_at, down_at, down_until, pause_at, inventory_at, stuck, at, off, n;
    SDL_Joystick *js[2];
} FakePad;
static FakePad  s_fake[FAKE_MAX];
static int      s_nfake = -1;
static uint32_t s_fake_rnd = 1;

static float fake_rand(void)
{
    s_fake_rnd = s_fake_rnd * 1103515245u + 12345u;
    return (float)((s_fake_rnd >> 8) & 0xffff) / 32768.0f - 1.0f;
}

static void fake_parse(void)
{
    s_nfake = 0;
    const char *p = getenv("D2_FAKE_PAD");
    while (p && *p && s_nfake < FAKE_MAX) {
        FakePad *f = &s_fake[s_nfake++];
        memset(f, 0, sizeof *f);
        f->push0 = f->push1 = f->a_at = f->down_at = f->down_until = f->pause_at = f->inventory_at = -1;
        while (*p && *p != ';') {
            char key[16] = "", val[32] = "";
            int n = 0;
            if (sscanf(p, "%15[^=;,]=%31[^;,]%n", key, val, &n) < 2 || n <= 0) {
                p++;
                continue;
            }
            p += n;
            if (!strcmp(key, "lx")) f->lx = (float)atof(val);
            else if (!strcmp(key, "ly")) f->ly = (float)atof(val);
            else if (!strcmp(key, "noise")) f->noise = (float)atof(val);
            else if (!strcmp(key, "float")) f->floating = atoi(val);
            else if (!strcmp(key, "mirror")) f->mirror = atoi(val);
            else if (!strcmp(key, "push")) sscanf(val, "%d-%d", &f->push0, &f->push1);
            else if (!strcmp(key, "a")) f->a_at = atoi(val);
            else if (!strcmp(key, "down")) {
                if (sscanf(val, "%d-%d", &f->down_at, &f->down_until) == 1)
                    f->down_until = f->down_at;
            }
            else if (!strcmp(key, "pause")) f->pause_at = atoi(val);
            else if (!strcmp(key, "inventory")) f->inventory_at = atoi(val);
            else if (!strcmp(key, "stuck")) f->stuck = atoi(val);
            else if (!strcmp(key, "at")) f->at = atoi(val);
            else if (!strcmp(key, "off")) f->off = atoi(val);
            if (*p == ',')
                p++;
        }
        if (*p == ';')
            p++;
    }
}

static Sint16 fake_axis(float v)
{
    v = v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
    return (Sint16)(v * 32767.0f);
}

int input_fake_pads(int tick)
{
    if (s_nfake < 0)
        fake_parse();
    if (!s_nfake)
        return 0;
    s_fake_clock = 1000u + (Uint32)tick * 40u;
    for (int i = 0; i < s_nfake; i++) {
        FakePad *f = &s_fake[i];
        if (tick < f->at)
            continue;
        if (f->off > 0 && tick >= f->off) {
            for (int k = 0; k < f->n; k++) {
                if (!f->js[k]) continue;
                SDL_JoystickID id = SDL_JoystickInstanceID(f->js[k]);
                SDL_JoystickClose(f->js[k]);
                f->js[k] = NULL;
                for (int j = 0; j < SDL_NumJoysticks(); j++)
                    if (SDL_JoystickGetDeviceInstanceID(j) == id && SDL_JoystickIsVirtual(j)) {
                        SDL_JoystickDetachVirtual(j);
                        break;
                    }
            }
            continue;
        }
        for (int k = f->n; k < (f->mirror ? 2 : 1); k++) { /* (el eco: el mismo modelo, mismo GUID) */
            SDL_VirtualJoystickDesc d;
            SDL_zero(d);
            d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
            d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
            d.naxes = SDL_CONTROLLER_AXIS_MAX;
            d.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
            d.vendor_id = 0x1d2a;
            d.product_id = (Uint16)(0x4000 + i);
            d.name = "D2 falso (como un RG40XX)";
            int idx = SDL_JoystickAttachVirtualEx(&d);
            f->js[k] = idx >= 0 ? SDL_JoystickOpen(idx) : NULL;
            if (!f->js[k])
                fprintf(stderr, "D2_FAKE_PAD: no pude crear el joystick virtual: %s\n", SDL_GetError());
            f->n = k + 1;
        }
        float lx = f->lx + f->noise * fake_rand(), ly = f->ly + f->noise * fake_rand();
        if (f->floating) { /* (un ADC suelto: salta a cualquier lado cada dos ticks) */
            if (tick % 2 == 0)
                f->fly = fake_rand();
            ly = f->fly;
        }
        if (tick >= f->push0 && tick <= f->push1)
            ly = 1.0f;
        for (int k = 0; k < f->n; k++) {
            if (!f->js[k])
                continue;
            SDL_JoystickSetVirtualAxis(f->js[k], SDL_CONTROLLER_AXIS_LEFTX, fake_axis(lx));
            SDL_JoystickSetVirtualAxis(f->js[k], SDL_CONTROLLER_AXIS_LEFTY, fake_axis(ly));
            SDL_JoystickSetVirtualButton(f->js[k], SDL_CONTROLLER_BUTTON_A, tick == f->a_at);
            SDL_JoystickSetVirtualButton(f->js[k], SDL_CONTROLLER_BUTTON_DPAD_DOWN,
                                         f->stuck || (tick >= f->down_at && tick <= f->down_until));
            SDL_JoystickSetVirtualButton(f->js[k], SDL_CONTROLLER_BUTTON_BACK, tick == f->pause_at);
            SDL_JoystickSetVirtualButton(f->js[k], SDL_CONTROLLER_BUTTON_START, tick == f->inventory_at);
        }
    }
    return 1;
}
#else
int input_fake_pads(int tick)
{
    (void)tick;
    return 0;
}
#endif

static void normalize(PlayerInput *p)
{
    float len = sqrtf(p->move_x * p->move_x + p->move_y * p->move_y);
    if (len > 1.0f) {
        p->move_x /= len;
        p->move_y /= len;
    }
}

/* Physical buttons on one pad, independent of player assignment and remaps. */
static int handheld_exit(Pad *pad, Uint8 button, int pressed)
{
    unsigned bit = button == SDL_CONTROLLER_BUTTON_START ? 1u :
                   button == SDL_CONTROLLER_BUTTON_BACK ? 2u : 0u;
    if (!bit)
        return 0;
    if (!pressed) {
        pad->exit_buttons &= ~bit;
        return 0;
    }
    pad->exit_buttons |= bit;
    return pad->exit_buttons == 3 && SDL_getenv("D2_HANDHELD_EXIT");
}

#ifdef D2_DESKTOP_CURSOR
static void cursor_activity(const SDL_Event *event)
{
    /* A second controller must not hide another player's mouse. */
    int multiplayer = s_roster_in_game && !s_solo_keyboard && s_roster_target != ROSTER_LEGACY;
    if (multiplayer && s_keyboard_owner[1] < 0) {
        video_mouse_visible(0);
        return;
    }
    if (!event || s_input_unfocused)
        return;
    switch (event->type) {
    case SDL_MOUSEMOTION:
        if (event->motion.which != SDL_TOUCH_MOUSEID && (event->motion.xrel || event->motion.yrel))
            video_mouse_visible(1);
        break;
    case SDL_MOUSEBUTTONDOWN:
        if (event->button.which != SDL_TOUCH_MOUSEID)
            video_mouse_visible(1);
        break;
    case SDL_MOUSEWHEEL:
        if (event->wheel.which != SDL_TOUCH_MOUSEID)
            video_mouse_visible(1);
        break;
    case SDL_CONTROLLERAXISMOTION:
        if (abs(event->caxis.value) < 12000)
            break;
        /* fall through */
    case SDL_CONTROLLERBUTTONDOWN:
        if (!multiplayer)
            video_mouse_visible(0);
        break;
    }
}
#endif

#ifdef D2_TOUCH
extern void touch_event(InputState *,const SDL_TouchFingerEvent *);
extern void touch_poll(InputState *,int);
static void touch_controller(void)
{
    if (!s_solo_keyboard || s_roster_target == ROSTER_LEGACY || input_roster_ready(1)) return;
    if (!input_num_pads()) {
        s_keyboard_owner[0] = 0;
        s_keyboard_joined = KEYBOARD_FALLBACK;
        s_roster_device[0][0] = 0;
        return;
    }
    for (int i=0;i<MAX_PADS;i++)
        if(s_pads[i].pad && s_pads[i].player==0) return;
    for (int i=0;i<MAX_PADS;i++) {
        Pad *pad=&s_pads[i];
        if(!pad->pad || pad->mirror || pad->stuck || pad->player>=0)continue;
        s_keyboard_owner[0]=-1;
        s_keyboard_joined=KEYBOARD_OFF;
        s_roster_target=0;
        roster_button(pad, SDL_CONTROLLER_BUTTON_A);
        return;
    }
}
#endif

void input_poll(InputState *in)
{
    static int scanned;
    if (!scanned && SDL_WasInit(SDL_INIT_GAMECONTROLLER)) {
        scanned = 1;
        int count = SDL_NumJoysticks();
        input_log("SDL joystick devices at startup: %d", count);
        for (int j = 0; j < count; ++j)
            open_pad(j); /* also handles devices present before event polling */
    }
    memset(in->right_y, 0, sizeof in->right_y);
    SDL_Event e;
#ifdef D2_DESKTOP_CURSOR
    cursor_activity(NULL);
#endif
    while (SDL_PollEvent(&e)) {
#ifdef D2_DESKTOP_CURSOR
        cursor_activity(&e);
#endif
        switch (e.type) {
#ifdef D2_TOUCH
        case SDL_FINGERUP: case SDL_FINGERDOWN: case SDL_FINGERMOTION:
            if(!s_input_unfocused) touch_event(in,&e.tfinger);
            break;
        case SDL_APP_WILLENTERBACKGROUND:
            touch_poll(in,1);
            input_clear_events(in);
            break;
#endif
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                s_input_unfocused = 1;
#ifdef D2_TOUCH
                touch_poll(in,1);
#endif
                for (int i = 0; i < MAX_PADS; ++i)
                    s_pads[i].exit_buttons = 0;
                input_clear_events(in);
                in->mouse_down = in->mouse_right_down = 0;
            } else if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                s_input_unfocused = 0;
            } else if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                video_refresh_scaling();
            }
            break;
        case SDL_QUIT:                    in->quit = 1; break;
        case SDL_CONTROLLERDEVICEADDED:   open_pad(e.cdevice.which); break;
        case SDL_CONTROLLERDEVICEREMOVED: close_pad(e.cdevice.which); break;
        case SDL_KEYDOWN:
#ifdef D2_TOUCH
            if (e.key.keysym.sym == SDLK_AC_BACK) { in->escape=1; break; }
#endif
            if (!s_input_unfocused) on_key(in, &e.key);
            break;
        case SDL_TEXTINPUT:
            if (s_name_input) {
                size_t used = strlen(in->name_text);
                snprintf(in->name_text + used, sizeof in->name_text - used, "%s", e.text.text);
            }
            break;
        case SDL_CONTROLLERBUTTONDOWN: {
            if (s_input_unfocused)
                break;
            int pad = pad_index(e.cbutton.which);
            if (pad >= 0 && handheld_exit(&s_pads[pad], e.cbutton.button, 1)) {
                fprintf(stderr, "handheld: Start + Select, requesting normal exit\n");
                in->quit = 1;
                return;
            }
            if (!s_roster_in_game || s_roster_target == ROSTER_LEGACY ||
                (pad >= 0 && s_pads[pad].player >= 0 && !s_pads[pad].mirror)) {
                if (e.cbutton.button != SDL_CONTROLLER_BUTTON_GUIDE)
                    in->any_press = 1;
                if (e.cbutton.button != SDL_CONTROLLER_BUTTON_GUIDE &&
                    e.cbutton.button != SDL_CONTROLLER_BUTTON_LEFTSTICK &&
                    e.cbutton.button != SDL_CONTROLLER_BUTTON_RIGHTSTICK)
                    in->cinema_press = 1;
            }
            on_button(in, &e.cbutton, 1);
            break;
        }
        case SDL_CONTROLLERBUTTONUP: {
            int pad = pad_index(e.cbutton.which);
            if (pad >= 0)
                handheld_exit(&s_pads[pad], e.cbutton.button, 0);
            on_button(in, &e.cbutton, 0);
            break;
        }
        case SDL_CONTROLLERAXISMOTION:    on_axis(in, &e.caxis); break;
        case SDL_MOUSEMOTION:
            in->mouse_x = e.motion.x;
            in->mouse_y = e.motion.y;
            video_map_mouse(&in->mouse_x, &in->mouse_y);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (s_input_unfocused)
                break;
            in->mouse_x = e.button.x;
            in->mouse_y = e.button.y;
            video_map_mouse(&in->mouse_x, &in->mouse_y);
            if (e.button.button == SDL_BUTTON_LEFT) {
                in->mouse_down = e.type == SDL_MOUSEBUTTONDOWN;
                in->mouse_pressed |= in->mouse_down;
                if (!s_roster_in_game && in->mouse_down && s_roster_target == 0 && s_keyboard_owner[0] < 0) {
                    s_keyboard_joined = KEYBOARD_JOINED;
                    s_keyboard_owner[0] = 0;
                    s_roster_target = ROSTER_LOCKED;
                }
                if (in->mouse_down && s_name_input)
                    in->name_click = 1;
                if (in->mouse_down && s_keyboard_joined == KEYBOARD_FALLBACK)
                    s_keyboard_joined = KEYBOARD_JOINED;
            } else if (e.button.button == SDL_BUTTON_RIGHT) {
                in->mouse_right_down = e.type == SDL_MOUSEBUTTONDOWN;
                in->mouse_right_pressed |= in->mouse_right_down;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN)
                in->any_press = in->cinema_press = 1;
            break;
        case SDL_MOUSEWHEEL:
            if (!s_input_unfocused)
                in->mouse_wheel += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
            break;
        }
    }

    for (int i = 0; i < MAX_PLAYERS; i++) {
        in->player[i].move_x = in->player[i].move_y = 0.0f;
        in->player[i].sprint = 0;
        memset(in->player[i].held, 0, sizeof in->player[i].held);
    }

    /* Teclado. Una tecla apretada desde antes de arrancar (la puede dejar
       así otro programa) no cuenta hasta que se suelta. */
    int nkeys = 0;
    const Uint8 *ks = SDL_GetKeyboardState(&nkeys);
    if (nkeys > SDL_NUM_SCANCODES)
        nkeys = SDL_NUM_SCANCODES;
    if (!s_keys_checked) {
        s_keys_checked = 1;
        for (int sc = 0; sc < nkeys; sc++)
            if (ks[sc]) {
                s_key_blocked[sc] = 1;
                input_log("key %s held at startup, ignored until released",
                          SDL_GetScancodeName((SDL_Scancode)sc));
            }
    }
    Uint8 k[SDL_NUM_SCANCODES];
    for (int sc = 0; sc < SDL_NUM_SCANCODES; sc++) {
        int down = sc < nkeys && ks[sc];
        if (!down && s_key_blocked[sc]) {
            s_key_blocked[sc] = 0;
            input_log("key %s released", SDL_GetScancodeName((SDL_Scancode)sc));
        }
        k[sc] = (Uint8)(down && !s_key_blocked[sc]);
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
        in->player[i].swap_skills &= SKILL_SWITCH_PRESSED;
    if (!s_capture_key)
        for (int layout = 0; layout < 2; layout++) {
            int player = keyboard_input_seat(layout);
            if (player < 0)
                continue;
            PlayerInput *p = &in->player[player];
            const int *keys = s_keys[layout];
            p->sprint |= k[keys[KEY_RUN]];
            p->move_x += k[keys[KEY_RIGHT]] - k[keys[KEY_LEFT]];
            p->move_y += k[keys[KEY_DOWN]] - k[keys[KEY_UP]];
            for (int i = 0; i < 4; i++)
                p->held[i] |= k[keys[KEY_SKILL_A + i]];
            p->held[0] |= k[layout ? SDL_SCANCODE_KP_ENTER : SDL_SCANCODE_RETURN];
            if (k[keys[KEY_SWITCH_SKILLS]])
                p->swap_skills |= SKILL_SWITCH_HELD;
        }

    if (s_input_unfocused) {
        for (int i = 0; i < MAX_PLAYERS; i++) {
            memset(in->player[i].held, 0, sizeof in->player[i].held);
            in->player[i].move_x = in->player[i].move_y = 0.0f;
            in->player[i].sprint = in->player[i].swap_skills = 0;
        }
        in->mouse_down = in->mouse_right_down = 0;
        return;
    }

    /* Joysticks: el stick (caminar) y correr se miran en cada tick */
    mirror_settle();
    roster_settle();
#ifdef D2_TOUCH
    touch_controller();
    touch_poll(in,0);
#endif
    for (int i = 0; i < MAX_PADS; i++) {
        Pad *pd = &s_pads[i];
        if (!pd->pad)
            continue;
        int active = pad_active(pd);
        Uint32 now = now_ms();
        if (now - pd->opened_at < GRACE_MS && (active & pd->armed)) {
            pd->armed &= ~active; /* apareció apenas se conectó: como si ya estuviera apretado */
            pd->stuck = 1;
        }
        int newly = ~active & ~pd->armed & ARM_ALL & ~ARM_STICK;
        /* El stick cuenta recién quieto CALM_MS (variando menos de STEADY) a menos de CENTER_MAX del medio, y ese
           lugar pasa a ser su medio (las palancas de ADC de las portátiles, como las Anbernic H700, no dan 0). Uno
           que flota (un modelo sin palanca) nunca queda quieto: no cuenta. Después, el medio sigue de a poco lo que
           dé quieto (se corren con el tiempo). */
        float lx = axis(pd->pad, SDL_CONTROLLER_AXIS_LEFTX), ly = axis(pd->pad, SDL_CONTROLLER_AXIS_LEFTY);
        if (!(pd->armed & ARM_STICK)) {
            if (!pd->calm_since || fabsf(lx - pd->sx) > STEADY || fabsf(ly - pd->sy) > STEADY || fabsf(lx) > CENTER_MAX ||
                fabsf(ly) > CENTER_MAX) {
                pd->sx = lx;
                pd->sy = ly;
                pd->calm_since = now ? now : 1;
            } else if (now - pd->calm_since >= CALM_MS) {
                pd->neutral_x = pd->cx = pd->sx;
                pd->neutral_y = pd->cy = pd->sy;
                pd->armed |= ARM_STICK;
                active = pad_active(pd);
                input_log("joystick %d: stick settled at (%.2f, %.2f), center calibrated", i + 1, pd->cx, pd->cy);
            }
        } else if (!(active & ARM_STICK) && fabsf(lx) <= CENTER_MAX && fabsf(ly) <= CENTER_MAX) {
            /* Never learn a slow intentional push as the new rest position. */
            float dx=lx-pd->neutral_x,dy=ly-pd->neutral_y;
            if (dx*dx+dy*dy <= .08f*.08f) {
                pd->cx += (lx - pd->cx) * 0.02f;
                pd->cy += (ly - pd->cy) * 0.02f;
            }
        }
        for (int bit = 1; bit <= ARM_RB; bit <<= 1)
            if (newly & bit)
                input_log("joystick %d: %s released, input enabled", i + 1, arm_name(bit));
        pd->armed |= newly;
        /* A launch button held during detection must not hide a pad forever. */
        if (pd->stuck && now - pd->opened_at >= GRACE_MS &&
            !(active & (ARM_ALL & ~ARM_STICK))) {
            int b = 0;
            while (b < SDL_CONTROLLER_BUTTON_MAX && !pd->held[b]) ++b;
            if (b == SDL_CONTROLLER_BUTTON_MAX) {
                pd->stuck = 0;
                input_log("controller %d ready after startup release", i + 1);
            }
        }
        int use = active & pd->armed;
#ifdef D2_ATMOS_TEST
        /* Independent of the startup event log limit. No keystroke logging. */
        static Uint32 reported[MAX_PADS];
        static unsigned moving[MAX_PADS];
        unsigned engaged=use & (ARM_STICK|ARM_DPAD);
        if (moving[i]!=engaged || (engaged && now-reported[i]>=1500)) {
            SDL_Log("motion pad=%d seat=%d raw=%.3f,%.3f center=%.3f,%.3f stick=%d dpad=%d",
                    i,pd->player,lx,ly,pd->cx,pd->cy,!!(use&ARM_STICK),!!(use&ARM_DPAD));
            reported[i]=now;
            moving[i]=engaged;
        }
#endif
        if ((use & ARM_STICK) && !pd->mirror) { /* (un eco que mueve el stick igual que su par) */
            for (int k = 0; k < MAX_PADS; k++) {
                const Pad *o = &s_pads[k];
                if (k == i || !o->pad || strcmp(o->guid, pd->guid) != 0 || !(o->armed & ARM_STICK))
                    continue;
                if (fabsf(axis(o->pad, SDL_CONTROLLER_AXIS_LEFTX) - axis(pd->pad, SDL_CONTROLLER_AXIS_LEFTX)) < 0.02f &&
                    fabsf(axis(o->pad, SDL_CONTROLLER_AXIS_LEFTY) - axis(pd->pad, SDL_CONTROLLER_AXIS_LEFTY)) < 0.02f) {
                    pd->last_ms[CODE_STICK + 2] = now;
                    mirror_check(k, CODE_STICK + 2);
                }
            }
        }
        if (use && !pd->mirror)
            join(i);
        if (pd->player < 0 || pd->mirror)
            continue;
        PlayerInput *p = &in->player[pd->player];
        float right_y = axis(pd->pad, SDL_CONTROLLER_AXIS_RIGHTY);
        if (pd->player < MAX_LOCAL && fabsf(right_y) > fabsf(in->right_y[pd->player]))
            in->right_y[pd->player] = right_y;
        if (stickless_for(pd->player) == PAD_STICKLESS) {
            if (!pd->ltrigger && !pad_button_held(pd, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) {
                p->move_x += pad_button_held(pd, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) -
                             pad_button_held(pd, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
                p->move_y += pad_button_held(pd, SDL_CONTROLLER_BUTTON_DPAD_DOWN) -
                             pad_button_held(pd, SDL_CONTROLLER_BUTTON_DPAD_UP);
            }
        } else if (use & ARM_STICK) {
            p->move_x += stick(pd, SDL_CONTROLLER_AXIS_LEFTX);
            p->move_y += stick(pd, SDL_CONTROLLER_AXIS_LEFTY);
        }
        int trigger = (use & ARM_RT) != 0;
        if (trigger && !pd->loot_trigger)
            in->panel_right[pd->player] = 1;
        if (trigger && !pd->loot_trigger && fabsf(p->move_x) + fabsf(p->move_y) < 0.1f)
            p->loot_cycle = 1;
        pd->loot_trigger = trigger;
        if (trigger)
            p->sprint = 1;
        static const SDL_GameControllerButton k_hold[4] = { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
                                                            SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y };
        for (int b = 0; b < 4; b++) { /* (los trabados desde que se conectó no cuentan) */
            SDL_GameControllerButton physical = mapping_physical(pd->player, k_hold[b]);
            if (action_button_held(pd, physical))
                p->held[b] = 1;
        }
        SDL_GameControllerButton skill_switch = mapping_physical(pd->player, SDL_CONTROLLER_BUTTON_LEFTSTICK);
        if (action_button_held(pd, skill_switch))
            p->swap_skills |= SKILL_SWITCH_HELD;
    }

    for (int i = 0; i < MAX_PLAYERS; i++)
        normalize(&in->player[i]);
}
