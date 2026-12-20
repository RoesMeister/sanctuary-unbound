#include "net.h"
#include "lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* La red local (net.h, docs/plan-lan.md). Mensajes: [largo u32][tipo u8][datos], todo en orden
   de la Pi (little endian); los controles van tal cual (PlayerInput): todas las máquinas tienen el
   mismo ejecutable (se revisa al unirse). */

#ifdef _WIN32
/* Windows: Winsock. Los sockets (SOCKET) se guardan en int, como en Linux: los números que da Windows
   entran de sobra, y INVALID_SOCKET queda en -1 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <time.h>
#define MSG_NOSIGNAL 0
#define sock_close(s) closesocket((SOCKET)(s))
#define sock_err() WSAGetLastError()
#define SOCK_AGAIN(e) ((e) == WSAEWOULDBLOCK || (e) == WSAEINTR)
#define SOCK_INPROGRESS(e) ((e) == WSAEWOULDBLOCK || (e) == WSAEINPROGRESS)
static void sock_nonblock(int s)
{
    u_long one = 1;
    ioctlsocket((SOCKET)s, FIONBIO, &one);
}
static void sock_init(void)
{
    static int done;
    WSADATA d;
    if (!done)
        done = WSAStartup(MAKEWORD(2, 2), &d) == 0;
}
static const char *sock_strerror(int e)
{
    static char b[32];
    snprintf(b, sizeof b, "error %d", e);
    return b;
}
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define sock_close(s) close(s)
#define sock_err() errno
#define SOCK_AGAIN(e) ((e) == EAGAIN || (e) == EWOULDBLOCK || (e) == EINTR)
#define SOCK_INPROGRESS(e) ((e) == EINPROGRESS)
#define sock_strerror(e) strerror(e)
#ifndef __EMSCRIPTEN__ /* (en el navegador no hay sockets: ver más abajo) */
static void sock_nonblock(int s)
{
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
}
#endif
static void sock_init(void)
{
}
#endif

#ifdef __EMSCRIPTEN__
/* El navegador no abre conexiones TCP ni UDP: todo pasa por d2port-servidor (tools/d2port-servidor.c) con
   WebSockets, con los mismos mensajes. Las conexiones son números de web/red.js: unirse abre /red/conectar,
   crear una partida /red/anfitrion (el servidor escucha por esta página y le pasa cada conexión que llega) y
   buscar pregunta a /red/buscar */
#include <emscripten.h>
EM_JS_DEPS(d2net, "$UTF8ToString");
EM_ASYNC_JS(int, web_net_open, (const char *path, int host), { return await Module.d2netOpen(UTF8ToString(path), host); });
EM_JS(int, web_net_send, (int fd, const void *b, int n), { return Module.d2netSend(fd, HEAPU8.slice(b, b + n)); });
EM_JS(int, web_net_recv, (int fd, void *b, int n), {
    var s = Module.d2net.socks[fd], got = 0;
    while (s && got < n && s.q.length) {
        var d = s.q[0], k = Math.min(n - got, d.length - s.off);
        HEAPU8.set(d.subarray(s.off, s.off + k), b + got);
        got += k;
        s.off += k;
        if (s.off >= d.length) {
            s.q.shift();
            s.off = 0;
        }
    }
    return got ? got : Module.d2netGone(s) ? 0 : -1;
});
EM_JS(void, web_net_close, (int fd), { Module.d2netClose(fd); });
EM_JS(int, web_net_accept, (int fd), { return Module.d2netAccept(fd); });
EM_JS(void, web_net_say, (int fd, const char *text), { Module.d2netSay(fd, UTF8ToString(text)); });
EM_JS(void, web_net_stop, (int fd), { Module.d2netStop(fd); });
EM_JS(void, web_net_find, (int port), { Module.d2netFind(port); });
/* La próxima respuesta de los que buscan: la IP y el texto ("D2PN!..."), 0 = no hay */
EM_JS(int, web_net_found, (char *ip, int ipn, char *msg, int msgn), {
    var f = Module.d2net.found.shift();
    if (!f)
        return 0;
    var put = function (s, at, cap) {
        var n = Math.min(s.length, cap - 1);
        for (var i = 0; i < n; i++)
            HEAPU8[at + i] = s.charCodeAt(i) & 255;
        HEAPU8[at + n] = 0;
    };
    put(f[0], ip, ipn);
    put(f[1], msg, msgn);
    return 1;
});
EM_JS(void, web_net_found_clear, (void), { Module.d2net.found = []; });
#undef sock_close
#define sock_close(s) web_net_close(s)
static int s_ctrl = -1; /* la conexión con el servidor de la partida que se creó acá (por ahí pasan las otras) */
static ssize_t sock_send(int fd, const void *b, size_t n)
{
    return web_net_send(fd, b, (int)n);
}
static ssize_t sock_recv(int fd, void *b, size_t n)
{
    int k = web_net_recv(fd, b, (int)n);
    if (k < 0)
        errno = EAGAIN;
    return k;
}
#else
#define sock_send(s, b, n) send(s, (const char *)(b), (int)(n), MSG_NOSIGNAL)
#define sock_recv(s, b, n) recv(s, (char *)(b), (int)(n), 0)
#endif

/* La misma versión del código en todas (D2_VERSION: el commit, CMakeLists.txt): con eso la Pi, Linux y
   Windows calculan lo mismo (sin FMA, ordenamientos iguales) y pueden jugar juntas */
#ifndef D2_VERSION
#define D2_VERSION "dev"
#endif
#define NET_MAGIC_TEXT "D2PN10 " D2_VERSION
/* (entera en el ejecutable: package-release.sh revisa que la Pi y Windows sean de la misma versión) */
const char d2_net_magic[] = NET_MAGIC_TEXT;
#define NET_MAGIC d2_net_magic
#define NET_RING    256 /* ticks de controles guardados (10 segundos) */
#define NET_HRING   64  /* resúmenes del estado guardados */
#define NET_TIMEOUT 15  /* Seconds without a complete message during a game. */

enum { M_HELLO = 1, M_WELCOME, M_LOBBY, M_START, M_INPUT, M_FRAME, M_HASH, M_ERROR,
       M_PROBE_REQUEST, M_PROBE_CHUNK, M_PROBE_END, M_HOST_JOIN, M_GUEST_JOIN, M_GUEST_JOIN_REFUSED };
#define NET_JOIN_SAVE_LIMIT (1024u * 1024u)

typedef struct {
    int      fd;                 /* -1 = esta misma (el anfitrión) o libre */
    int      used;
    uint8_t *in, *out;
    size_t   in_len, in_cap, out_len, out_cap;
    int      hello;              /* ya dijo quién es */
    long     probe_pos, probe_end;
    int      num, seats[MAX_LOCAL]; /* local input index to session seat */
    int      cls[MAX_LOCAL], level[MAX_LOCAL], diffmax[MAX_LOCAL];
    char    *save[MAX_LOCAL];
    size_t   save_len[MAX_LOCAL];
    time_t   seen;
    uint32_t hash_tick[NET_HRING];
    uint64_t hash_val[NET_HRING];
    uint8_t  hash_have[NET_HRING];
} Peer;

static int      s_role, s_listen = -1, s_udp = -1, s_disc = -1;
static Peer     s_peer[NET_MAX_PEERS]; /* el anfitrión: [0] es él; los otros: [0] es el anfitrión */
static int      s_npeers;
static char     s_err[160];
static char s_mismatch[160];

const char *net_mismatch(void) { return s_mismatch; }
static int      s_has_err;
static NetStart s_start;
static unsigned s_departed_players;
static int      s_started;
static int      s_lobby_n, s_lobby_cls[MAX_PLAYERS], s_lobby_level[MAX_PLAYERS], s_lobby_owner[MAX_PLAYERS], s_lobby_diff[MAX_PLAYERS];
/* Los controles de cada tick: los repartidos (todas) y, el anfitrión, los que va juntando */
static PlayerInput s_frame[NET_RING][MAX_PLAYERS];
static uint32_t    s_frame_tick[NET_RING];
static uint8_t     s_frame_ok[NET_RING];
static PlayerInput s_pend[NET_RING][MAX_PLAYERS];
static uint32_t    s_pend_tick[NET_RING];
static uint8_t     s_pend_have[NET_RING][NET_MAX_PEERS];
static uint32_t    s_next_build; /* el anfitrión: el próximo tick a repartir */
static NetHostJoin s_host_join;
static uint32_t    s_host_join_tick = UINT32_MAX;
static int         s_guest_join_slot, s_guest_join_seat = -1;
static uint32_t    s_my_hash_tick[NET_HRING];
static uint64_t    s_my_hash[NET_HRING];
static uint8_t     s_my_hash_have[NET_HRING];
static FILE       *s_probe_source, *s_probe_sink;
static int         s_probe_done;

static void fail(const char *msg);

/* ---- Bytes ---- */

static int buf_add(uint8_t **b, size_t *len, size_t *cap, const void *data, size_t n)
{
    if (*len + n > *cap) {
        size_t c = *cap ? *cap : 4096;
        while (c < *len + n)
            c *= 2;
        uint8_t *nb = realloc(*b, c);
        if (!nb)
            return -1;
        *b = nb;
        *cap = c;
    }
    memcpy(*b + *len, data, n);
    *len += n;
    return 0;
}

typedef struct {
    uint8_t *d;
    size_t   len, cap;
} Msg;

static void m_bytes(Msg *m, const void *p, size_t n) { buf_add(&m->d, &m->len, &m->cap, p, n); }
static void m_u8(Msg *m, unsigned v) { uint8_t b = (uint8_t)v; m_bytes(m, &b, 1); }
static void m_u32(Msg *m, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    m_bytes(m, b, 4);
}
static void m_u64(Msg *m, uint64_t v)
{
    m_u32(m, (uint32_t)v);
    m_u32(m, (uint32_t)(v >> 32));
}

static void m_begin(Msg *m, int type)
{
    memset(m, 0, sizeof *m);
    m_u32(m, 0); /* (el largo, al final) */
    m_u8(m, (unsigned)type);
}

typedef struct {
    const uint8_t *d;
    size_t         len, pos;
    int            bad;
} Rd;

static uint32_t r_u8(Rd *r)
{
    if (r->pos + 1 > r->len) {
        r->bad = 1;
        return 0;
    }
    return r->d[r->pos++];
}
static uint32_t r_u32(Rd *r)
{
    if (r->pos + 4 > r->len) {
        r->bad = 1;
        return 0;
    }
    const uint8_t *b = r->d + r->pos;
    r->pos += 4;
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
static uint64_t r_u64(Rd *r)
{
    uint64_t lo = r_u32(r);
    return lo | (uint64_t)r_u32(r) << 32;
}
static const uint8_t *r_bytes(Rd *r, size_t n)
{
    if (r->pos + n > r->len) {
        r->bad = 1;
        return NULL;
    }
    const uint8_t *p = r->d + r->pos;
    r->pos += n;
    return p;
}

/* ---- Conexiones ---- */

static void send_to(Peer *p, Msg *m)
{
    uint32_t n = (uint32_t)m->len;
    m->d[0] = (uint8_t)n;
    m->d[1] = (uint8_t)(n >> 8);
    m->d[2] = (uint8_t)(n >> 16);
    m->d[3] = (uint8_t)(n >> 24);
    if (p->fd >= 0)
        buf_add(&p->out, &p->out_len, &p->out_cap, m->d, m->len);
}

static void flush_peer(Peer *p)
{
    while (p->fd >= 0 && p->out_len > 0) {
        ssize_t k = sock_send(p->fd, p->out, p->out_len);
        if (k <= 0) {
            if (k < 0 && SOCK_AGAIN(sock_err()))
                return;
            /* Se cortó: lo que falta se tira y la conexión queda, para que read_peer lo vea en el próximo
               net_poll y avise (cerrarla acá, en silencio, dejaba a la partida esperando sus controles para
               siempre: pasaba cuando el envío de net_input llegaba antes que el aviso de que se fue) */
            p->out_len = 0;
            return;
        }
        memmove(p->out, p->out + k, p->out_len - (size_t)k);
        p->out_len -= (size_t)k;
    }
}

static void flush_all(void)
{
    for (int i = 0; i < s_npeers; i++)
        flush_peer(&s_peer[i]);
}

static void broadcast(Msg *m) /* a todos los que están conectados (el anfitrión: las otras máquinas) */
{
    for (int i = 0; i < s_npeers; i++)
        if (s_peer[i].fd >= 0 && s_peer[i].hello)
            send_to(&s_peer[i], m);
}

void net_probe_source(FILE *file)
{
    s_probe_source = file;
}

void net_probe_request(FILE *file)
{
    long offset = ftell(file);
    if (offset < 0) {
        fail("Could not locate LAN synchronization history");
        return;
    }
    s_probe_sink = file;
    s_probe_done = 0;
    Msg m;
    m_begin(&m, M_PROBE_REQUEST);
    m_bytes(&m, NET_MAGIC, strlen(NET_MAGIC) + 1);
    m_u64(&m, (uint64_t)offset);
    send_to(&s_peer[0], &m);
    free(m.d);
    flush_all();
}

int net_probe_complete(void)
{
    return s_probe_done;
}

/* Bound the queued output and leave the host's append position untouched. */
static void pump_probe(Peer *p)
{
    if (!p->probe_end || p->probe_pos >= p->probe_end || p->out_len || !s_probe_source)
        return;
    uint8_t bytes[16384];
    long end = ftell(s_probe_source);
    long remaining = p->probe_end - p->probe_pos;
    size_t count = remaining < (long)sizeof bytes ? (size_t)remaining : sizeof bytes;
    if (end < 0 || fseek(s_probe_source, p->probe_pos, SEEK_SET) != 0)
        return;
    size_t got = fread(bytes, 1, count, s_probe_source);
    if (fseek(s_probe_source, end, SEEK_SET) != 0 || got != count)
        return;
    Msg m;
    m_begin(&m, M_PROBE_CHUNK);
    m_bytes(&m, bytes, count);
    send_to(p, &m);
    free(m.d);
    p->probe_pos += (long)count;
    if (p->probe_pos == p->probe_end) {
        m_begin(&m, M_PROBE_END);
        m_u64(&m, (uint64_t)p->probe_end);
        send_to(p, &m);
        free(m.d);
    }
}

static void set_socket(int fd)
{
#ifdef __EMSCRIPTEN__
    (void)fd; /* (las del navegador no esperan ni juntan: web/red.js; el servidor las pone sin juntar) */
#else
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one); /* (los controles, ya: sin juntarlos) */
    sock_nonblock(fd);
#endif
}

/* D2_NET_BIND=ip (pruebas): escuchar solo en esa dirección (127.0.0.1: en Windows no pregunta el
   firewall); si no, en todas (en el navegador escucha d2port-servidor, que mira lo mismo) */
#ifndef __EMSCRIPTEN__
static uint32_t bind_addr(void)
{
    struct in_addr in;
    const char *b = getenv("D2_NET_BIND");
    return b && inet_pton(AF_INET, b, &in) == 1 ? in.s_addr : htonl(INADDR_ANY);
}
#endif

static void peer_free(Peer *p)
{
    if (p->fd >= 0)
        sock_close(p->fd);
    free(p->in);
    free(p->out);
    for (int k = 0; k < MAX_LOCAL; k++)
        free(p->save[k]);
    memset(p, 0, sizeof *p);
    p->fd = -1;
}

static void fail(const char *msg)
{
    if (s_has_err)
        return;
    s_has_err = 1;
    snprintf(s_err, sizeof s_err, "%s", msg);
    fprintf(stderr, "red: %s\n", msg);
    if (s_role == NET_HOST) { /* que se enteren las otras */
        Msg m;
        m_begin(&m, M_ERROR);
        m_bytes(&m, msg, strlen(msg) + 1);
        broadcast(&m);
        free(m.d);
        flush_all();
    }
}

/* ---- El lobby ---- */

static int lobby_count(void)
{
    int n = 0;
    for (int i = 0; i < s_npeers; i++)
        if (s_peer[i].used && (i == 0 || s_peer[i].hello))
            n += s_peer[i].num;
    return n;
}

static void send_lobby(void)
{
    Msg m;
    m_begin(&m, M_LOBBY);
    m_u8(&m, (unsigned)lobby_count());
    for (int i = 0; i < s_npeers; i++)
        if (s_peer[i].used && (i == 0 || s_peer[i].hello))
            for (int k = 0; k < s_peer[i].num; k++) {
                m_u8(&m, (unsigned)i);
                m_u8(&m, (unsigned)s_peer[i].cls[k]);
                m_u8(&m, (unsigned)s_peer[i].level[k]);
                m_u8(&m, (unsigned)s_peer[i].diffmax[k]);
            }
    broadcast(&m);
    free(m.d);
}

static void set_local(Peer *p, const NetLocal *mine)
{
    p->num = mine->num < 1 ? 1 : mine->num > MAX_LOCAL ? MAX_LOCAL : mine->num;
    for (int k = 0; k < p->num; k++) {
        p->cls[k] = mine->cls[k];
        p->level[k] = mine->level[k];
        p->diffmax[k] = mine->diffmax[k];
        p->save_len[k] = mine->save[k] ? mine->save_len[k] : 0;
        p->save[k] = malloc(p->save_len[k] + 1);
        if (p->save[k]) {
            if (p->save_len[k])
                memcpy(p->save[k], mine->save[k], p->save_len[k]);
            p->save[k][p->save_len[k]] = '\0';
        }
    }
}

static void reset_state(void)
{
    s_probe_source = s_probe_sink = NULL;
    s_probe_done = 0;
    for (int i = 0; i < NET_MAX_PEERS; i++)
        peer_free(&s_peer[i]);
    s_npeers = 0;
    s_has_err = s_started = 0;
    s_err[0] = '\0';
    s_mismatch[0] = '\0';
    for (int i = 0; i < MAX_PLAYERS; i++)
        free(s_start.save[i]);
    memset(&s_start, 0, sizeof s_start);
    memset(s_frame_ok, 0, sizeof s_frame_ok);
    memset(s_pend_have, 0, sizeof s_pend_have);
    memset(s_my_hash_have, 0, sizeof s_my_hash_have);
    for (int i = 0; i < NET_RING; i++)
        s_pend_tick[i] = s_frame_tick[i] = UINT32_MAX;
    s_next_build = 0;
    s_departed_players = 0;
    free(s_host_join.save);
    s_host_join = (NetHostJoin){0};
    s_host_join_tick = UINT32_MAX;
    s_guest_join_seat = -1;
    s_lobby_n = 0;
}

static int      s_host_mode; /* lo que anuncia el anfitrión (NetLocal.mode) */
static unsigned s_host_id;   /* un número de esta partida: el que busca junta las respuestas de la misma
                                (la misma máquina contesta por su IP y por 127.0.0.1) */

int net_character_matches(const char *save, size_t len, int mode)
{
    static const char key[] = "hardcore ";
    int hardcore = 0;
    while (save && len) {
        const char *end = memchr(save, '\n', len);
        size_t line_len = end ? (size_t)(end - save) : len;
        if (line_len >= sizeof key && !memcmp(save, key, sizeof key - 1)) {
            if (hardcore || save[sizeof key - 1] != '0' ||
                line_len <= sizeof key || save[sizeof key] != ' ')
                return 0;
            hardcore = 1;
        }
        if (!end)
            break;
        len -= line_len + 1;
        save = end + 1;
    }
    return hardcore == ((mode & NET_MODE_HARDCORE) != 0);
}

int net_host(int port, const NetLocal *mine)
{
    for (int k = 0; k < mine->num; k++)
        if (!net_character_matches(mine->save[k], mine->save_len[k], mine->mode))
            return -1;
    net_close();
    reset_state();
    sock_init();
    s_host_mode = mine->mode;
    s_host_id = (unsigned)time(NULL) * 2654435761u ^ (unsigned)clock() ^ (unsigned)(uintptr_t)&mine;
#ifdef __EMSCRIPTEN__
    char path[48];
    snprintf(path, sizeof path, "/red/anfitrion?p=%d", port);
    s_listen = s_ctrl = web_net_open(path, 1);
    if (s_listen < 0) { /* (no está el servidor, o el puerto ya está ocupado) */
        fprintf(stderr, "red: no pude escuchar en el puerto %d (d2port-servidor)\n", port);
        s_listen = s_ctrl = -1;
        return -1;
    }
#else
    s_listen = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (s_listen < 0)
        return -1;
    int one = 1;
#ifndef _WIN32 /* (en Windows SO_REUSEADDR deja que otro use el mismo puerto: no hace falta) */
    setsockopt(s_listen, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = bind_addr();
    a.sin_port = htons((uint16_t)port);
    if (bind(s_listen, (struct sockaddr *)&a, sizeof a) != 0 || listen(s_listen, NET_MAX_PEERS) != 0) {
        fprintf(stderr, "red: no pude escuchar en el puerto %d: %s\n", port, sock_strerror(sock_err()));
        sock_close(s_listen);
        s_listen = -1;
        return -1;
    }
    sock_nonblock(s_listen);
    /* Las respuestas a los que buscan partidas (UDP, el mismo puerto) */
    s_udp = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (s_udp >= 0) {
        setsockopt(s_udp, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
        if (bind(s_udp, (struct sockaddr *)&a, sizeof a) != 0) {
            sock_close(s_udp);
            s_udp = -1;
        } else {
            sock_nonblock(s_udp);
        }
    }
#endif
    s_role = NET_HOST;
    s_npeers = 1;
    Peer *me = &s_peer[0];
    me->used = 1;
    me->fd = -1;
    me->hello = 1;
    set_local(me, mine);
    printf("red: esperando en el puerto %d (%s)\n", port, net_my_ip());
    return 0;
}

static int join_failed(const char *host, int port, const char *detail)
{
    char message[sizeof s_err];
    snprintf(message, sizeof message, "%s (%s:%d, %s)",
             tr("No pude conectarme a esa partida"), host, port, detail);
    fail(message);
    return -1;
}

int net_join(const char *host, int port, const NetLocal *mine)
{
    net_close();
    reset_state();
    sock_init();
#ifdef __EMSCRIPTEN__
    char path[128];
    int fd = -1;
    if (host[0] && (strspn(host, "0123456789.") == strlen(host) || !strcmp(host, "localhost"))) {
        snprintf(path, sizeof path, "/red/conectar?a=%.64s&p=%d", host, port);
        fd = web_net_open(path, 0); /* (el servidor espera hasta 3 segundos a que conteste) */
    }
    if (fd < 0)
        return join_failed(host, port, "d2port-servidor");
#else
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    char ps[16];
    snprintf(ps, sizeof ps, "%d", port);
    int resolved = getaddrinfo(host, ps, &hints, &res);
    if (resolved != 0 || !res) {
        char detail[32];
        snprintf(detail, sizeof detail, "DNS %d", resolved);
        return join_failed(host, port, detail);
    }
    /* Sin bloquear el menú más de 3 segundos si no hay nadie en esa IP */
    int fd = (int)socket(res->ai_family, res->ai_socktype, res->ai_protocol), ok = 0, why = 0;
    if (fd >= 0) {
        sock_nonblock(fd);
        if (connect(fd, res->ai_addr, (int)res->ai_addrlen) == 0) {
            ok = 1;
        } else if (SOCK_INPROGRESS(sock_err())) { /* (select: el WSAPoll de Windows no avisa si no conecta) */
            fd_set w, e;
            FD_ZERO(&w);
            FD_ZERO(&e);
            FD_SET(fd, &w);
            FD_SET(fd, &e);
            struct timeval tv = { 3, 0 };
            int err = 0, sel = select(fd + 1, NULL, &w, &e, &tv);
            socklen_t el = sizeof err;
            if (sel < 0 || (sel > 0 && getsockopt(fd, SOL_SOCKET, SO_ERROR, (char *)&err, &el) != 0))
                err = sock_err();
            ok = sel > 0 && FD_ISSET(fd, &w) && !FD_ISSET(fd, &e) && err == 0;
            why = sel == 0 ? -1 : err;
        } else {
            why = sock_err();
        }
    } else {
        why = sock_err();
    }
    freeaddrinfo(res);
    if (!ok) {
        if (fd >= 0)
            sock_close(fd);
        char detail[32];
        snprintf(detail, sizeof detail, "TCP %d", why);
        return join_failed(host, port, why == -1 ? tr("El anfitrión no contesta") : detail);
    }
#endif
    set_socket(fd);
    s_role = NET_CLIENT;
    s_npeers = 1;
    Peer *h = &s_peer[0];
    h->used = h->hello = 1;
    h->fd = fd;
    h->seen = time(NULL);
    if (getenv("D2_NET_PROBE_FETCH"))
        return 0;
    Msg m;
    m_begin(&m, M_HELLO);
    m_bytes(&m, NET_MAGIC, strlen(NET_MAGIC) + 1);
    int num = mine->num < 1 ? 1 : mine->num > MAX_LOCAL ? MAX_LOCAL : mine->num;
    m_u8(&m, (unsigned)num);
    for (int k = 0; k < num; k++) {
        m_u8(&m, (unsigned)mine->cls[k]);
        m_u8(&m, (unsigned)mine->level[k]);
        m_u8(&m, (unsigned)mine->diffmax[k]);
        size_t n = mine->save[k] ? mine->save_len[k] : 0;
        m_u32(&m, (uint32_t)n);
        if (n)
            m_bytes(&m, mine->save[k], n);
    }
    send_to(h, &m);
    free(m.d);
    flush_all();
    printf("red: conectado a %s:%d\n", host, port);
    return 0;
}

/* ---- Los controles ---- */

static void put_frame(uint32_t tick, const PlayerInput *all, int n)
{
    int i = (int)(tick % NET_RING);
    memset(s_frame[i], 0, sizeof s_frame[i]);
    memcpy(s_frame[i], all, (size_t)n * sizeof *all);
    s_frame_tick[i] = tick;
    s_frame_ok[i] = 1;
}

static void publish_host_join(uint32_t tick, PlayerInput *input)
{
    NetHostJoin *join = &s_host_join;
    Peer *host = &s_peer[join->owner];
    int player = join->player;
    s_host_join_tick = tick;
    s_departed_players &= ~(1u << player);
    input[player] = (PlayerInput){0};
    for (unsigned offset = 1; offset < NET_RING; offset++) {
        unsigned i = (tick + offset) % NET_RING;
        if (s_pend_tick[i] == tick + offset)
            s_pend[i][player] = (PlayerInput){0};
    }
    if (host->num == join->local_seat)
        host->num++;
    host->seats[join->local_seat] = player;
    if (s_start.num_players == player)
        s_start.num_players++;
    s_start.owner[player] = join->owner;
    Msg m;
    m_begin(&m, M_HOST_JOIN);
    m_u32(&m, tick);
    m_u8(&m, player);
    m_u8(&m, join->cls);
    m_u8(&m, join->owner);
    m_u8(&m, join->local_seat);
    m_u32(&m, (uint32_t)join->save_len);
    m_bytes(&m, join->save, join->save_len);
    broadcast(&m);
    free(m.d);
}

/* El anfitrión: reparte los ticks que ya tienen los controles de todas las máquinas */
static void build_frames(void)
{
    if (s_role != NET_HOST || !s_started || s_has_err)
        return;
    for (;;) {
        uint32_t t = s_next_build;
        int i = (int)(t % NET_RING), all = 1;
        if (t >= (uint32_t)s_start.delay) {
            if (s_pend_tick[i] != t)
                return;
            for (int p = 0; p < s_npeers && all; p++)
                all = !s_peer[p].used || !s_peer[p].hello || s_pend_have[i][p];
        } else { /* (los primeros, quietos) */
            memset(s_pend[i], 0, sizeof s_pend[i]);
        }
        if (!all)
            return;
        if (s_host_join.save && s_host_join_tick == UINT32_MAX)
            publish_host_join(t, s_pend[i]);
        for (int p = 0; p < s_start.num_players; p++) {
            if (s_pend[i][p].disconnected)
                s_departed_players |= 1u << p;
            if (s_departed_players & (1u << p))
                s_pend[i][p] = (PlayerInput){ .disconnected = 1 };
        }
        put_frame(t, s_pend[i], s_start.num_players);
        Msg m;
        m_begin(&m, M_FRAME);
        m_u32(&m, t);
        m_u8(&m, (unsigned)s_start.num_players);
        m_bytes(&m, s_pend[i], (size_t)s_start.num_players * sizeof(PlayerInput));
        broadcast(&m);
        free(m.d);
        s_pend_tick[i] = UINT32_MAX;
        memset(s_pend_have[i], 0, sizeof s_pend_have[i]);
        s_next_build = t + 1;
    }
}

static void host_input(int peer, uint32_t tick, const PlayerInput *in, int n)
{
    if (tick < s_next_build || tick >= s_next_build + NET_RING) /* (viejo o demasiado adelantado) */
        return;
    int i = (int)(tick % NET_RING);
    if (s_pend_tick[i] != tick) {
        s_pend_tick[i] = tick;
        memset(s_pend[i], 0, sizeof s_pend[i]);
        memset(s_pend_have[i], 0, sizeof s_pend_have[i]);
    }
    Peer *p = &s_peer[peer];
    for (int k = 0; k < n && k < p->num; k++) {
        int seat = p->seats[k];
        s_pend[i][seat] = in[k];
        s_pend[i][seat].disconnected = in[k].disconnected != 0;
    }
    s_pend_have[i][peer] = 1;
    build_frames();
}

static int queue_player_join(NetHostJoin join)
{
    Peer *owner = &s_peer[join.owner];
    if (s_role != NET_HOST || !s_started || s_has_err || s_host_join.save ||
        !join.save || !join.save_len || join.save_len > NET_JOIN_SAVE_LIMIT ||
        !net_character_matches(join.save, join.save_len, s_start.mode) ||
        join.player < 0 || join.player >= MAX_PLAYERS || join.player > s_start.num_players ||
        join.local_seat < 0 || join.local_seat >= MAX_LOCAL || join.local_seat > owner->num)
        return 0;
    if (join.local_seat < owner->num &&
        (owner->seats[join.local_seat] != join.player ||
         !(s_departed_players & (1u << join.player))))
        return 0;
    if (join.local_seat == owner->num && join.player != s_start.num_players)
        return 0;
    s_host_join = join;
    s_host_join_tick = UINT32_MAX;
    return 1;
}

int net_queue_host_join(NetHostJoin join)
{
    join.owner = 0;
    return queue_player_join(join);
}

int net_request_guest_join(NetHostJoin join)
{
    if (s_role != NET_CLIENT || !s_started || s_has_err || s_guest_join_seat >= 0 ||
        !join.save || !join.save_len || join.save_len > NET_JOIN_SAVE_LIMIT)
        return 0;
    Msg m;
    m_begin(&m, M_GUEST_JOIN);
    m_u8(&m, join.local_seat);
    m_u8(&m, join.cls);
    m_u32(&m, (uint32_t)join.save_len);
    m_bytes(&m, join.save, join.save_len);
    send_to(&s_peer[0], &m);
    free(m.d);
    s_guest_join_slot = join.slot;
    s_guest_join_seat = join.local_seat;
    flush_all();
    return 1;
}

int net_guest_join_pending(void)
{
    return s_guest_join_seat >= 0;
}

int net_take_host_join(uint32_t tick, NetHostJoin *join)
{
    if (!s_host_join.save || s_host_join_tick != tick)
        return 0;
    *join = s_host_join;
    s_host_join = (NetHostJoin){0};
    s_host_join_tick = UINT32_MAX;
    return 1;
}

void net_send_input(uint32_t tick, const PlayerInput *in, int n)
{
    if (!s_started || s_has_err)
        return;
    if (s_role == NET_HOST) {
        host_input(0, tick, in, n);
    } else if (s_role == NET_CLIENT) {
        Msg m;
        m_begin(&m, M_INPUT);
        m_u32(&m, tick);
        m_u8(&m, (unsigned)n);
        m_bytes(&m, in, (size_t)n * sizeof *in);
        send_to(&s_peer[0], &m);
        free(m.d);
    }
    flush_all();
}

int net_frame(uint32_t tick, PlayerInput *all)
{
    int i = (int)(tick % NET_RING);
    if (!s_started || !s_frame_ok[i] || s_frame_tick[i] != tick)
        return 0;
    memcpy(all, s_frame[i], sizeof s_frame[i]);
    return 1;
}

/* ---- El resumen del estado ---- */

static void check_hash(int peer)
{
    Peer *p = &s_peer[peer];
    for (int k = 0; k < NET_HRING; k++) {
        if (!p->hash_have[k] || !s_my_hash_have[k] || p->hash_tick[k] != s_my_hash_tick[k])
            continue;
        if (p->hash_val[k] != s_my_hash[k]) {
            snprintf(s_mismatch, sizeof s_mismatch, "LAN mismatch tick=%u machine=%d host=%016llx peer=%016llx",
                    (unsigned)p->hash_tick[k], peer + 1, (unsigned long long)s_my_hash[k],
                    (unsigned long long)p->hash_val[k]);
            fprintf(stderr, "%s\n", s_mismatch);
            char msg[160];
            snprintf(msg, sizeof msg, tr("Las máquinas se separaron (la %d, en el tick %u)"), peer + 1, (unsigned)p->hash_tick[k]);
            fail(msg);
        }
        p->hash_have[k] = 0;
    }
}

void net_send_hash(uint32_t tick, uint64_t hash)
{
    if (!s_started || s_has_err)
        return;
    int k = (int)((tick / 25u) % NET_HRING);
    if (s_role == NET_HOST) {
        s_my_hash_tick[k] = tick;
        s_my_hash[k] = hash;
        s_my_hash_have[k] = 1;
        for (int p = 1; p < s_npeers; p++)
            check_hash(p);
    } else if (s_role == NET_CLIENT) {
        Msg m;
        m_begin(&m, M_HASH);
        m_u32(&m, tick);
        m_u64(&m, hash);
        send_to(&s_peer[0], &m);
        free(m.d);
        flush_all();
    }
}

/* ---- Lo que llega ---- */

/* La que se une no entra: se le dice por qué (en español: la otra lo traduce al mostrarlo, con su
   idioma) y se la saca */
static void refuse(Peer *p, const char *why)
{
    Msg m;
    m_begin(&m, M_ERROR);
    m_bytes(&m, why, strlen(why) + 1);
    send_to(p, &m);
    free(m.d);
    flush_peer(p);
    peer_free(p);
}

static void on_hello(int pi, Rd *r)
{
    Peer *p = &s_peer[pi];
    const uint8_t *magic = r_bytes(r, strlen(NET_MAGIC) + 1);
    if (!magic || memcmp(magic, NET_MAGIC, strlen(NET_MAGIC) + 1) != 0) {
        fprintf(stderr, "red: la máquina %d tiene otra versión del juego: no entra\n", pi + 1);
        refuse(p, "Otra versión del juego: hace falta la misma en todas");
        return;
    }
    p->num = (int)r_u8(r);
    p->num = p->num < 1 ? 1 : p->num > MAX_LOCAL ? MAX_LOCAL : p->num;
    for (int k = 0; k < p->num; k++) {
        p->cls[k] = (int)r_u8(r);
        p->level[k] = (int)r_u8(r);
        p->diffmax[k] = (int)r_u8(r);
        uint32_t n = r_u32(r);
        const uint8_t *d = r_bytes(r, n);
        if (!d || !net_character_matches((const char *)d, n, s_host_mode)) {
            refuse(p, s_host_mode & NET_MODE_HARDCORE ? "Hardcore characters only" : "Softcore characters only");
            return;
        }
        p->save[k] = malloc((size_t)n + 1);
        if (p->save[k] && d) {
            memcpy(p->save[k], d, n);
            p->save[k][n] = '\0';
            p->save_len[k] = n;
        }
    }
    if (r->bad || lobby_count() + p->num > MAX_PLAYERS || s_started) {
        fprintf(stderr, "red: la máquina %d no entra (llena o ya empezó)\n", pi + 1);
        refuse(p, "La partida está llena o ya empezó");
        return;
    }
    p->hello = 1;
    printf("red: se unió la máquina %d con %d jugador%s\n", pi + 1, p->num, p->num > 1 ? "es" : "");
    send_lobby();
}

static void on_start(Rd *r)
{
    NetStart *s = &s_start;
    s->gameplay.walk_pct = r_u8(r);
    s->gameplay.run_pct = r_u8(r);
    s->gameplay.no_stamina = r_u8(r);
    s->gameplay.identification = r_u8(r);
    s->gameplay.god_mode = r_u8(r);
    s->gameplay.unlimited_mana = r_u8(r);
    s->gameplay.durability = r_u8(r);
    s->gameplay.scroll_stacks = r_u8(r);
    s->gameplay.death_penalties = r_u8(r);
    s->gameplay.potion_match_tier = r_u8(r);
    s->seed = r_u32(r);
    s->epoch = (long long)r_u64(r);
    s->diff = (int)r_u8(r);
    s->mode = (int)r_u8(r);
    s->terror = (int)r_u8(r);
    s->delay = (int)r_u8(r);
    s->me = (int)r_u8(r);
    s->num_players = (int)r_u8(r);
    for (int i = 0; i < s->num_players && i < MAX_PLAYERS; i++) {
        s->owner[i] = (int)r_u8(r);
        s->cls[i] = (int)r_u8(r);
        uint32_t n = r_u32(r);
        const uint8_t *d = r_bytes(r, n);
        s->save[i] = malloc((size_t)n + 1);
        if (s->save[i] && d) {
            memcpy(s->save[i], d, n);
            s->save[i][n] = '\0';
            s->save_len[i] = n;
        }
    }
    if (r->bad) {
        fail(tr("El anfitrión mandó un comienzo que no se entiende"));
        return;
    }
    s_started = 1;
    printf("red: empieza la partida (%d jugadores, esta máquina es la %d)\n", s->num_players, s->me + 1);
}

static void on_message(int pi, int type, Rd *r)
{
    Peer *p = &s_peer[pi];
    p->seen = time(NULL);
    switch (type) {
    case M_PROBE_REQUEST:
        if (s_role == NET_HOST && !p->hello && p->probe_pos == p->probe_end &&
            s_started && s_probe_source) {
            size_t len = strlen(NET_MAGIC) + 1;
            const uint8_t *magic = r_bytes(r, len);
            uint64_t offset = r_u64(r);
            long end = fflush(s_probe_source) == 0 ? ftell(s_probe_source) : -1;
            if (!magic || r->bad || memcmp(magic, NET_MAGIC, len) || end < 0 ||
                offset != (uint64_t)p->probe_pos || offset > (uint64_t)end) {
                refuse(p, "Invalid LAN synchronization history position");
                break;
            }
            p->probe_end = end;
            if (p->probe_pos == p->probe_end) {
                Msg m;
                m_begin(&m, M_PROBE_END);
                m_u64(&m, (uint64_t)end);
                send_to(p, &m);
                free(m.d);
            }
        }
        break;
    case M_PROBE_CHUNK:
        if (s_role == NET_CLIENT && s_probe_sink && !s_probe_done &&
            fwrite(r->d, 1, r->len, s_probe_sink) != r->len)
            fail("Could not write LAN synchronization probe");
        break;
    case M_PROBE_END:
        if (s_role == NET_CLIENT && s_probe_sink) {
            uint64_t end = r_u64(r);
            long received = ftell(s_probe_sink);
            if (r->bad || received < 0 || (uint64_t)received != end)
                fail("Incomplete LAN synchronization history");
            else
                s_probe_done = 1;
        }
        break;
    case M_HELLO:
        if (s_role == NET_HOST && !p->hello)
            on_hello(pi, r);
        break;
    case M_LOBBY:
        if (s_role == NET_CLIENT) {
            s_lobby_n = (int)r_u8(r);
            for (int i = 0; i < s_lobby_n && i < MAX_PLAYERS; i++) {
                s_lobby_owner[i] = (int)r_u8(r);
                s_lobby_cls[i] = (int)r_u8(r);
                s_lobby_level[i] = (int)r_u8(r);
                s_lobby_diff[i] = (int)r_u8(r);
            }
        }
        break;
    case M_START:
        if (s_role == NET_CLIENT && !s_started)
            on_start(r);
        break;
    case M_INPUT:
        if (s_role == NET_HOST && p->hello) {
            uint32_t tick = r_u32(r);
            int n = (int)r_u8(r);
            const uint8_t *d = r_bytes(r, (size_t)n * sizeof(PlayerInput));
            if (d && n <= MAX_LOCAL) {
                PlayerInput in[MAX_LOCAL];
                memcpy(in, d, (size_t)n * sizeof *in);
                host_input(pi, tick, in, n);
            }
        }
        break;
    case M_GUEST_JOIN:
        if (s_role == NET_HOST && s_started && p->hello) {
            int seat = r_u8(r);
            int cls = r_u8(r);
            uint32_t len = r_u32(r);
            const uint8_t *save = r_bytes(r, len);
            char *copy = save && len && len <= NET_JOIN_SAVE_LIMIT && seat < p->num ?
                malloc((size_t)len + 1) : NULL;
            if (copy) {
                memcpy(copy, save, len);
                copy[len] = '\0';
                NetHostJoin join = {
                    .player = p->seats[seat], .local_seat = seat, .cls = cls, .owner = pi,
                    .save = copy, .save_len = len
                };
                if (queue_player_join(join))
                    break;
                free(copy);
            }
            Msg m;
            m_begin(&m, M_GUEST_JOIN_REFUSED);
            send_to(p, &m);
            free(m.d);
        }
        break;
    case M_GUEST_JOIN_REFUSED:
        if (s_role == NET_CLIENT)
            s_guest_join_seat = -1;
        break;
    case M_HOST_JOIN:
        if (s_role == NET_CLIENT && s_started) {
            uint32_t tick = r_u32(r);
            int player = r_u8(r);
            int cls = r_u8(r);
            int owner = r_u8(r);
            int seat = r_u8(r);
            uint32_t len = r_u32(r);
            const uint8_t *save = r_bytes(r, len);
            if (!save || !len || len > NET_JOIN_SAVE_LIMIT || s_host_join.save ||
                player >= MAX_PLAYERS || owner >= NET_MAX_PEERS || seat >= MAX_LOCAL) {
                fail("Invalid host player join");
                break;
            }
            char *copy = malloc((size_t)len + 1);
            if (!copy) {
                fail("Could not load joining player");
                break;
            }
            memcpy(copy, save, len);
            copy[len] = '\0';
            int local = owner == s_start.me && seat == s_guest_join_seat;
            s_host_join = (NetHostJoin){
                .player = player, .local_seat = seat, .slot = local ? s_guest_join_slot : 0,
                .cls = cls, .owner = owner, .save = copy, .save_len = len
            };
            if (local)
                s_guest_join_seat = -1;
            s_host_join_tick = tick;
        }
        break;
    case M_FRAME:
        if (s_role == NET_CLIENT) {
            uint32_t tick = r_u32(r);
            int n = (int)r_u8(r);
            const uint8_t *d = r_bytes(r, (size_t)n * sizeof(PlayerInput));
            if (d && n <= MAX_PLAYERS) {
                PlayerInput all[MAX_PLAYERS];
                memcpy(all, d, (size_t)n * sizeof(PlayerInput));
                put_frame(tick, all, n);
            }
        }
        break;
    case M_HASH:
        if (s_role == NET_HOST) {
            uint32_t tick = r_u32(r);
            uint64_t h = r_u64(r);
            int k = (int)((tick / 25u) % NET_HRING);
            p->hash_tick[k] = tick;
            p->hash_val[k] = h;
            p->hash_have[k] = 1;
            check_hash(pi);
        }
        break;
    case M_ERROR:
        if (s_role == NET_CLIENT) {
            char msg[160];
            size_t n = r->len - r->pos < sizeof msg - 1 ? r->len - r->pos : sizeof msg - 1;
            memcpy(msg, r->d + r->pos, n);
            msg[n] = '\0';
            fail(msg);
        }
        break;
    default:
        break;
    }
}

/* Se cortó la conexión con esa máquina */
static void peer_closed(int pi)
{
    Peer *p = &s_peer[pi];
    char msg[96];
    if (s_role == NET_CLIENT)
        snprintf(msg, sizeof msg, "%s", tr("Se cortó la conexión con el anfitrión"));
    else
        snprintf(msg, sizeof msg, tr("Se fue la máquina %d"), pi + 1);
    int was = p->hello;
    sock_close(p->fd);
    p->fd = -1;
    if (s_role == NET_HOST && pi > 0) {
        if (s_host_join.save && s_host_join.owner == pi && s_host_join_tick == UINT32_MAX) {
            free(s_host_join.save);
            s_host_join = (NetHostJoin){0};
        }
        if (s_started && was)
            for (int k = 0; k < p->num; k++)
                s_departed_players |= 1u << p->seats[k];
        peer_free(p);
        if (was && !s_started)
            send_lobby();
        return;
    }
    if (!s_probe_done)
        fail(msg);
}

static void read_peer(int pi)
{
    Peer *p = &s_peer[pi];
    int closed = 0;
    for (;;) {
        uint8_t buf[16384];
        ssize_t k = sock_recv(p->fd, buf, sizeof buf);
        if (k > 0) {
            buf_add(&p->in, &p->in_len, &p->in_cap, buf, (size_t)k);
            continue;
        }
        if (k < 0 && SOCK_AGAIN(sock_err()))
            break;
        closed = 1; /* (lo que llegó antes se lee igual: el anfitrión manda por qué no se entra y cierra) */
        break;
    }
    size_t pos = 0;
    while (p->in_len - pos >= 5) {
        const uint8_t *b = p->in + pos;
        uint32_t n = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        if (n < 5 || n > (64u << 20)) {
            fail(tr("Llegó algo que no se entiende"));
            return;
        }
        if (p->in_len - pos < n)
            break;
        Rd r = { b + 5, n - 5, 0, 0 };
        on_message(pi, b[4], &r);
        if (!s_peer[pi].used && s_role == NET_HOST) /* (lo echó on_hello) */
            return;
        pos += n;
    }
    if (pos) {
        memmove(p->in, p->in + pos, p->in_len - pos);
        p->in_len -= pos;
    }
    if (closed && s_peer[pi].used && s_peer[pi].fd >= 0)
        peer_closed(pi);
}

void net_poll(void)
{
    if (s_role == NET_OFF)
        return;
    if (s_role == NET_HOST && s_listen >= 0 && (!s_started || s_probe_source)) {
        for (;;) {
#ifdef __EMSCRIPTEN__
            int fd = web_net_accept(s_listen);
#else
            int fd = (int)accept(s_listen, NULL, NULL);
#endif
            if (fd < 0)
                break;
            int slot = -1;
            for (int i = 1; i < NET_MAX_PEERS && slot < 0; i++)
                if (!s_peer[i].used)
                    slot = i;
            if (slot < 0) {
                sock_close(fd);
                continue;
            }
            set_socket(fd);
            Peer *p = &s_peer[slot];
            memset(p, 0, sizeof *p);
            p->used = 1;
            p->fd = fd;
            p->seen = time(NULL);
            if (slot >= s_npeers)
                s_npeers = slot + 1;
        }
    }
    if (s_role == NET_HOST && s_udp >= 0 && !s_has_err) { /* "¿hay partidas?" */
        for (;;) {
            char q[16];
            struct sockaddr_in from;
            socklen_t fl = sizeof from;
            ssize_t k = recvfrom(s_udp, q, (int)sizeof q, 0, (struct sockaddr *)&from, &fl);
            if (k <= 0)
                break;
            if (k >= 5 && memcmp(q, "D2PN?", 5) == 0) {
                char a[40]; /* (el número entero: con 16 se cortaba y sendto leía de más) */
                int players = lobby_count(), mode = s_host_mode;
                if (s_started) {
                    players = 0;
                    for (int i = 0; i < s_start.num_players; i++)
                        players += !(s_departed_players & (1u << i));
                    mode |= NET_DISCOVERY_RUNNING;
                }
                int n = snprintf(a, sizeof a, "D2PN!%d %d %u", players, mode, s_host_id);
                if (n > 0 && n < (int)sizeof a)
                    sendto(s_udp, a, n, 0, (struct sockaddr *)&from, fl);
            }
        }
    }
#ifdef __EMSCRIPTEN__
    if (s_role == NET_HOST && s_listen >= 0 && !s_started) { /* (en el navegador contesta el servidor) */
        char a[40];
        snprintf(a, sizeof a, "D2PN!%d %d %u", lobby_count(), s_host_mode, s_host_id);
        web_net_say(s_listen, a);
    }
#endif
    for (int i = 0; i < s_npeers; i++) {
        Peer *p = &s_peer[i];
        if (!p->used || p->fd < 0)
            continue;
        read_peer(i);
        if (s_has_err)
            break;
        if (s_role == NET_HOST && s_peer[i].used && s_peer[i].fd >= 0)
            pump_probe(&s_peer[i]);
        if (s_peer[i].used && s_peer[i].fd >= 0 && time(NULL) - s_peer[i].seen > NET_TIMEOUT && s_started) {
            printf("red: timeout peer %d after %lld seconds without a message\n",
                   i + 1, (long long)(time(NULL) - s_peer[i].seen));
            peer_closed(i);
            if (s_has_err)
                break;
        }
    }
    build_frames();
    flush_all();
}

int net_role(void)
{
    return s_role;
}

int net_lobby(int *cls, int *level, int *owner, int *diffmax, int max)
{
    int n = 0;
    if (s_role == NET_HOST) {
        for (int i = 0; i < s_npeers; i++)
            if (s_peer[i].used && (i == 0 || s_peer[i].hello))
                for (int k = 0; k < s_peer[i].num && n < max; k++, n++) {
                    cls[n] = s_peer[i].cls[k];
                    level[n] = s_peer[i].level[k];
                    owner[n] = i;
                    if (diffmax)
                        diffmax[n] = s_peer[i].diffmax[k];
                }
        return n;
    }
    for (; n < s_lobby_n && n < max; n++) {
        cls[n] = s_lobby_cls[n];
        level[n] = s_lobby_level[n];
        owner[n] = s_lobby_owner[n];
        if (diffmax)
            diffmax[n] = s_lobby_diff[n];
    }
    return n;
}

int net_start(int diff, int mode, int terror, uint32_t seed, long long epoch, GameplaySettings gameplay)
{
    if (s_role != NET_HOST || s_started || mode != s_host_mode)
        return -1;
    NetStart *s = &s_start;
    s->gameplay = gameplay;
    s->seed = seed;
    s->epoch = epoch;
    s->diff = diff;
    s->mode = mode;
    s->terror = terror;
    s->delay = NET_DELAY;
    s->num_players = 0;
    for (int i = 0; i < s_npeers; i++) {
        Peer *p = &s_peer[i];
        if (!p->used || (i > 0 && !p->hello))
            continue;
        for (int k = 0; k < p->num && s->num_players < MAX_PLAYERS; k++) {
            int j = s->num_players++;
            p->seats[k] = j;
            s->owner[j] = i;
            s->cls[j] = p->cls[k];
            s->save_len[j] = p->save_len[k];
            s->save[j] = malloc(p->save_len[k] + 1);
            if (s->save[j]) {
                memcpy(s->save[j], p->save[k] ? p->save[k] : "", p->save_len[k]);
                s->save[j][p->save_len[k]] = '\0';
            }
        }
    }
    for (int i = 1; i < s_npeers; i++) { /* a cada una, con su número */
        Peer *p = &s_peer[i];
        if (!p->used || !p->hello || p->fd < 0)
            continue;
        Msg m;
        m_begin(&m, M_START);
        m_u8(&m, s->gameplay.walk_pct);
        m_u8(&m, s->gameplay.run_pct);
        m_u8(&m, s->gameplay.no_stamina);
        m_u8(&m, s->gameplay.identification);
        m_u8(&m, s->gameplay.god_mode);
        m_u8(&m, s->gameplay.unlimited_mana);
        m_u8(&m, s->gameplay.durability);
        m_u8(&m, s->gameplay.scroll_stacks);
        m_u8(&m, s->gameplay.death_penalties);
        m_u8(&m, s->gameplay.potion_match_tier);
        m_u32(&m, s->seed);
        m_u64(&m, (uint64_t)s->epoch);
        m_u8(&m, (unsigned)s->diff);
        m_u8(&m, (unsigned)s->mode);
        m_u8(&m, (unsigned)s->terror);
        m_u8(&m, (unsigned)s->delay);
        m_u8(&m, (unsigned)i);
        m_u8(&m, (unsigned)s->num_players);
        for (int j = 0; j < s->num_players; j++) {
            m_u8(&m, (unsigned)s->owner[j]);
            m_u8(&m, (unsigned)s->cls[j]);
            m_u32(&m, (uint32_t)s->save_len[j]);
            m_bytes(&m, s->save[j], s->save_len[j]);
        }
        send_to(p, &m);
        free(m.d);
    }
    s->me = 0;
    /* Lobby clients can stay silent while other players choose characters.
       Start the gameplay timeout together for all connected machines. */
    time_t started_at = time(NULL);
    for (int i = 1; i < s_npeers; i++)
        if (s_peer[i].used && s_peer[i].hello && s_peer[i].fd >= 0)
            s_peer[i].seen = started_at;
    s_started = 1;
    if (s_listen >= 0 && !getenv("D2_NET_PROBE_RECORD")) { /* Only probe clients enter after start. */
#ifdef __EMSCRIPTEN__
        web_net_stop(s_listen); /* (la conexión con el servidor sigue: por ahí pasan las otras, en s_ctrl) */
#else
        sock_close(s_listen);
#endif
        s_listen = -1;
    }
    build_frames(); /* (los primeros ticks, quietos) */
    flush_all();
    printf("red: empieza la partida con %d jugadores en %d máquinas\n", s->num_players, s_npeers);
    return 0;
}

const NetStart *net_started(void)
{
    return s_started ? &s_start : NULL;
}

const char *net_error(void)
{
    return s_has_err ? s_err : NULL;
}

void net_close(void)
{
    flush_all();
#ifdef __EMSCRIPTEN__
    for (int i = 0; i < NET_MAX_PEERS; i++) /* (las otras antes que la del servidor, por la que pasan) */
        peer_free(&s_peer[i]);
    if (s_ctrl >= 0)
        sock_close(s_ctrl);
    s_ctrl = -1;
#else
    if (s_listen >= 0)
        sock_close(s_listen);
    if (s_udp >= 0)
        sock_close(s_udp);
#endif
    s_listen = s_udp = -1;
    for (int i = 0; i < NET_MAX_PEERS; i++)
        peer_free(&s_peer[i]);
    s_npeers = 0;
    s_role = NET_OFF;
    s_started = 0;
    free(s_host_join.save);
    s_host_join = (NetHostJoin){0};
    s_host_join_tick = UINT32_MAX;
}

/* ---- Buscar partidas ---- */

static char     s_found[8][64];
static int      s_found_players[8], s_found_mode[8], s_nfound;
static unsigned s_found_id[8];

/* Las direcciones de difusión de cada red de esta máquina (en el orden de la red): con
   255.255.255.255 sola, Windows la manda por una sola placa, a veces la virtual de WSL o Hyper-V (en el
   navegador pregunta d2port-servidor, con las mismas) */
#ifndef __EMSCRIPTEN__
static int bcast_addrs(uint32_t *out, int max)
{
    int n = 0;
#ifdef _WIN32
    ULONG size = 16384;
    IP_ADAPTER_ADDRESSES *list = malloc(size);
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG r = list ? GetAdaptersAddresses(AF_INET, flags, NULL, list, &size) : ERROR_NOT_ENOUGH_MEMORY;
    if (r == ERROR_BUFFER_OVERFLOW) {
        free(list);
        list = malloc(size);
        r = list ? GetAdaptersAddresses(AF_INET, flags, NULL, list, &size) : ERROR_NOT_ENOUGH_MEMORY;
    }
    for (IP_ADAPTER_ADDRESSES *ad = r == NO_ERROR ? list : NULL; ad && n < max; ad = ad->Next) {
        if (ad->OperStatus != IfOperStatusUp || ad->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
            continue;
        for (IP_ADAPTER_UNICAST_ADDRESS *u = ad->FirstUnicastAddress; u && n < max; u = u->Next) {
            if (u->Address.lpSockaddr->sa_family != AF_INET || u->OnLinkPrefixLength == 0 || u->OnLinkPrefixLength > 30)
                continue;
            uint32_t ip = ntohl(((struct sockaddr_in *)u->Address.lpSockaddr)->sin_addr.s_addr);
            uint32_t mask = 0xFFFFFFFFu << (32 - u->OnLinkPrefixLength);
            out[n++] = htonl(ip | ~mask);
        }
    }
    free(list);
#else
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) == 0)
        for (struct ifaddrs *i = list; i && n < max; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_BROADCAST) && i->ifa_broadaddr)
                out[n++] = ((struct sockaddr_in *)i->ifa_broadaddr)->sin_addr.s_addr;
    freeifaddrs(list);
#endif
    return n;
}
#endif

/* La pregunta a toda la red (a cada red de la máquina, a 255.255.255.255 y a esta misma, por si la
   partida está en la misma PC); la primera vez abre el socket y empieza la lista (después la lista se
   mantiene: preguntar de nuevo solo agrega o actualiza) */
void net_discover_start(void)
{
#ifdef __EMSCRIPTEN__
    if (s_disc < 0) { /* (en el navegador pregunta el servidor: s_disc solo dice que se está buscando) */
        s_nfound = 0;
        s_disc = 1;
        web_net_found_clear();
    }
    web_net_find(NET_PORT);
#else
    if (s_disc < 0) {
        sock_init();
        s_nfound = 0;
        s_disc = (int)socket(AF_INET, SOCK_DGRAM, 0);
        if (s_disc < 0)
            return;
        int one = 1;
        setsockopt(s_disc, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one);
        sock_nonblock(s_disc);
    }
    uint32_t to[18];
    int n = bcast_addrs(to, 16);
    to[n++] = htonl(INADDR_BROADCAST);
    to[n++] = htonl(INADDR_LOOPBACK);
    for (int i = 0; i < n; i++) {
        struct sockaddr_in a;
        memset(&a, 0, sizeof a);
        a.sin_family = AF_INET;
        a.sin_port = htons(NET_PORT);
        a.sin_addr.s_addr = to[i];
        sendto(s_disc, "D2PN?", 5, 0, (struct sockaddr *)&a, sizeof a);
    }
#endif
}

/* Una respuesta "D2PN!jugadores modo número" de la IP: una nueva, o la misma (por su número o su IP) con los
   jugadores de ahora; de la misma, mejor la IP de la red que 127.0.0.1 */
static void found_answer(const char *ip, const char *a)
{
    if (strncmp(a, "D2PN!", 5) != 0)
        return;
    int players = 0, mode = 0;
    unsigned id = 0;
    sscanf(a + 5, "%d %d %u", &players, &mode, &id);
    int at = 0;
    while (at < s_nfound && !(id && s_found_id[at] == id) && strcmp(s_found[at], ip) != 0)
        at++;
    if (at >= 8)
        return;
    if (at == s_nfound || (strcmp(s_found[at], "127.0.0.1") == 0 && strcmp(ip, "127.0.0.1") != 0))
        snprintf(s_found[at], sizeof s_found[0], "%s", ip);
    if (at == s_nfound)
        s_nfound++;
    s_found_players[at] = players;
    s_found_mode[at] = mode;
    s_found_id[at] = id;
}

int net_discover_poll(char (*hosts)[64], int *players, int *modes, int max)
{
#ifdef __EMSCRIPTEN__
    char ip[64], a[64];
    while (s_disc >= 0 && web_net_found(ip, sizeof ip, a, sizeof a))
        found_answer(ip, a);
#else
    while (s_disc >= 0) {
        char a[32];
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        ssize_t k = recvfrom(s_disc, a, (int)sizeof a - 1, 0, (struct sockaddr *)&from, &fl);
        if (k <= 0)
            break;
        a[k] = '\0';
        char ip[64];
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
        found_answer(ip, a);
    }
#endif
    int n = s_nfound < max ? s_nfound : max;
    for (int i = 0; i < n; i++) {
        snprintf(hosts[i], 64, "%.63s", s_found[i]);
        players[i] = s_found_players[i];
        modes[i] = s_found_mode[i];
    }
    return n;
}

void net_discover_stop(void)
{
#ifndef __EMSCRIPTEN__ /* (en el navegador no hay nada que cerrar) */
    if (s_disc >= 0)
        sock_close(s_disc);
#endif
    s_disc = -1;
}

const char *net_my_ip(void)
{
    static char ip[64];
    ip[0] = '\0';
#ifdef __EMSCRIPTEN__
    /* La del servidor (la página la pone en D2_SERVIDOR_IP): las otras máquinas se conectan a él */
    const char *e = getenv("D2_SERVIDOR_IP");
    snprintf(ip, sizeof ip, "%s", e ? e : "");
    return ip;
#elif defined(_WIN32)
    /* La de la placa por la que sale todo: "conectar" un UDP afuera (no se manda nada) y preguntar */
    sock_init();
    int s = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0)
        return ip;
    struct sockaddr_in to, me;
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_port = htons(53);
    to.sin_addr.s_addr = htonl(0x08080808);
    socklen_t ml = sizeof me;
    if (connect(s, (struct sockaddr *)&to, sizeof to) == 0 && getsockname(s, (struct sockaddr *)&me, &ml) == 0)
        inet_ntop(AF_INET, &me.sin_addr, ip, sizeof ip);
    sock_close(s);
    return ip;
#else
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) != 0)
        return ip;
    for (struct ifaddrs *i = list; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && strcmp(i->ifa_name, "lo") != 0) {
            inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, ip, sizeof ip);
            break;
        }
    freeifaddrs(list);
    return ip;
#endif
}

