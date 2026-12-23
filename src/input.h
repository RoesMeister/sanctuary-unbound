#ifndef INPUT_H
#define INPUT_H

/* Los jugadores de una partida (8, como el original: en red, de varias máquinas) y los de una
   máquina (los joysticks; con dos, la pantalla partida) */
#define MAX_PLAYERS 8
#define MAX_LOCAL   4
enum { SKILL_SWITCH_PRESSED = 1, SKILL_SWITCH_HELD = 2 };

typedef struct {
    float move_x, move_y; /* dirección en pantalla (-1..1, y hacia abajo) */
    int   sprint;         /* botón de correr apretado (R2 / gatillo derecho) */

    /* Eventos de un solo disparo: los consume el siguiente tick de lógica */
    int action;         /* A: atacar, levantar un objeto o hablar */
    int button[4];      /* A, B, X e Y: cada uno tira la habilidad de su casillero */
    int skill_tree;     /* abrir el árbol de habilidades (Select + Y; teclado: T / U) */
    int stats_page;     /* abrir los atributos (Select + X; teclado: G / H) */
    int potion_life;    /* LB: la primera poción de vida del cinturón */
    int potion_mana;    /* LT: la primera de maná */
    int potion_stamina;
    int swap_skills; /* pressed/held at input collection, then a skill-set command */
    int automap;        /* R1 (o Tab): abrir o cerrar el automapa */
    int loot_cycle, swap_weapons;
    int chat;           /* R3, o C para el 1 y N para el 2: la lista de frases (¡Ayuda!, Gracias...) */
    int belt;           /* casilla del cinturón a tomar (1 a 4; 0 = ninguna): cruceta ← ↑ → ↓, o 1-4 / 7-0 */
    int inventory;      /* Select, o Tab / I para el 1 y P para el 2 */
    int nav_up, nav_down, nav_left, nav_right; /* moverse en el inventario */
    int drop;           /* X, o Q para el 1 y M para el 2: tirar el objeto elegido */
    int back;           /* B, o Retroceso para el 1 y Suprimir para el 2: cerrar diálogos y tiendas */
    int held[4];        /* A, B, X e Y mantenidos ahora (no son eventos): para canalizar (Vincular demonio) */
    int gameplay_command, hostility_target;
    int disconnected;   /* Set by the LAN host when building synchronized frames. */
    int always_run;     /* la opción "correr siempre" de su máquina (en red viaja con los controles) */
} PlayerInput;

/* El primer joystick que se usa maneja al jugador 1 y el segundo al jugador
   2 (lo que estaba apretado al conectarlo no cuenta hasta soltarlo: así un
   joystick que se ve como dos, con un botón trabado, no molesta). En el
   joystick se camina con el stick izquierdo, se corre con el gatillo derecho
   (RT / R2), R1 abre el automapa y la cruceta toma las pociones del
   cinturón (← 1, ↑ 2, → 3, ↓ 4; en los paneles, la cruceta los recorre). En
   la PC el teclado sirve para los dos: WASD + Shift izquierdo y 1-4 para el
   1, flechas + Shift derecho y 7-0 para el 2. Los botones A, B, X e Y son
   cuatro casilleros de habilidad (teclado: Espacio, E, R, F para el 1 y
   Enter, J, L, O para el 2). */
typedef struct {
    int guide_tab[MAX_PLAYERS]; /* Physical shoulder edge, independent of gameplay bindings. */
    int panel_left[MAX_PLAYERS], panel_right[MAX_PLAYERS]; /* local trigger edges */
    PlayerInput player[MAX_PLAYERS]; /* los joysticks llenan los primeros MAX_LOCAL; en red, todos los de la partida */

    /* El mouse controla al jugador 1 */
    int mouse_x, mouse_y;
    int mouse_down;
    char name_text[32];
    int name_accept, name_erase, name_click;
    int name_dx, name_dy;
    float right_y[MAX_LOCAL]; /* local right-stick axis for reading NPC dialogue */

    /* Eventos de menú: vienen de cualquier teclado o joystick */
    int menu_up, menu_down, menu_left, menu_right;
    int menu_back;   /* B, Retroceso */
    int menu_delete; /* X, Suprimir */
    int confirm; /* Enter, Espacio o botón A */
    int start;   /* botón Start */
    unsigned local_pause_requests; /* Bit per local player for the pause button. */
    int escape;  /* tecla Esc */
    int quit;    /* cerrar la ventana o Select + Start */
    int cinema_press; /* fresh press allowed to skip a movie */
    int any_press; /* se apretó una tecla, un botón del joystick o del mouse (saltear una cinemática) */
    int mouse_pressed; /* Left-button edge for menu hit targets. */
    int mouse_right_down, mouse_right_pressed, mouse_wheel;
    int key_pressed;   /* Raw SDL scancode for keyboard assignment. */
    int mapping_button; /* Physical remappable button index + 1, or zero. */
    int player_mapping_button[MAX_LOCAL];
} InputState;

enum { INPUT_MAPPING_COUNT = 10 };
#define INPUT_MAPPING_VERSION 4
void input_mapping_factory(int *mapping);
enum {
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_RUN,
    KEY_SKILL_A, KEY_SKILL_B, KEY_SKILL_X, KEY_SKILL_Y,
    KEY_BELT_1, KEY_BELT_2, KEY_BELT_3, KEY_BELT_4,
    KEY_INVENTORY, KEY_SKILL_TREE, KEY_STATS, KEY_MAP, KEY_DROP, KEY_BACK, KEY_CHAT,
    KEY_LIFE, KEY_MANA, KEY_SWITCH_SKILLS, KEY_SWAP_WEAPONS, KEY_PAUSE,
    KEY_ACTION_COUNT
};
enum { KEYMAP_OK, KEYMAP_IN_USE, KEYMAP_RESERVED, KEYMAP_SAVE_FAILED };
int input_keyboard_assign(int player, int action, int scancode);
int input_keyboard_reset(int player);
int input_keyboard_capture(int enabled);
const char *input_keyboard_name(int player, int action);
const char *input_keyboard_hint(int controller_action);
void input_mapping_default(int *out);
int input_mapping_valid(const int *mapping);
void input_mapping_bind(int player, const int *mapping);
enum { PAD_DUAL_STICK, PAD_STICKLESS, PAD_SINGLE_STICK, PAD_STICK_MODE_COUNT };
void input_stickless_bind(int player, const int *mode);
int input_stickless(void);
int input_stickless_default(void);
void input_stickless_set_default(int mode);
const char *input_stick_mode_name(int mode);
void input_mapping_clear_bindings(void);
void input_mapping_view(int player);
int input_mapping_view_keyboard(void);
void input_mapping_exchange(int *mapping, int action, int physical);
void input_mapping_load(const char *save_dir);
void input_mapping_swap(int action, int physical);
void input_mapping_reset(void);
enum { PAD_NINTENDO, PAD_XBOX, PAD_PLAYSTATION, PAD_STYLE_COUNT };
void input_mapping_set_style(int style);
void input_mapping_upgrade(int *mapping, int style, int version);
void input_mapping_save_primary(const int *mapping, int style, int mode);
int input_mapping_default_style(void);
int input_mapping_style(void);
void input_mapping_bind_style(int player, const int *style);
const char *input_mapping_style_name(int style);
const char *input_face_name(int style, int physical);
int input_mapping_shoulder(int button);
const char *input_mapping_name(int action);
int input_mapping_physical_index(int action);
void input_roster_reset(void);
void input_roster_begin(void);
void input_roster_auto_single(void);
void input_roster_wait(int player);
void input_roster_enter_game(void);
int input_roster_accepts_gameplay(int player);
void input_roster_solo_layout(int enabled);
int input_roster_ready(int player);
int input_roster_keyboard(int player); /* 0 = controller, 1 = WASD, 2 = arrows */
int input_shared_keyboard(void);
void input_name_entry(int enabled);
int input_roster_missing(int player);
void input_roster_release(int player);
void input_roster_remove(int player);
void input_poll(InputState *in);
int  input_any(const InputState *in); /* ¿se apretó o se movió algo? */
void input_clear_events(InputState *in);
int  input_num_pads(void);
void input_shutdown(void);
/* D2_FAKE_PAD (pruebas sin ventana): mueve los joysticks virtuales al tick `tick` (los crea la primera vez); 0 si
   no hay. Ver input.c. */
int  input_fake_pads(int tick);

#endif
