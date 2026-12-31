/* Only present in D2_AUTH_TEST. A client submits one input per consumed
   snapshot, so the existing input delay bounds how far ahead the host gets. */
enum { AUTH_RING = NET_DELAY + 2 };
static AuthFrame auth_frames[AUTH_RING];
static uint32_t auth_received, auth_consumed;

void net_auth_begin(void)
{
    s_authority = 1;
    auth_received = auth_consumed = 0;
}

static void auth_encode(Msg *m, const AuthFrame *f)
{
    m_begin(m, M_AUTH_FRAME);
    m_u32(m, f->tick);
    m_u32(m, f->act);
    m_u32(m, f->players);
    m_u32(m, f->units);
    m_u32(m, f->drops);
    for (unsigned i = 0; i < f->players; i++) {
        const AuthPlayer *a = &f->player[i];
        m_u32(m, a->x); m_u32(m, a->y); m_u32(m, a->hp);
        m_u32(m, a->mana); m_u32(m, a->cls); m_u32(m, a->level);
    }
    for (unsigned i = 0; i < f->units; i++) {
        const AuthUnit *a = &f->unit[i];
        m_u32(m, a->x); m_u32(m, a->y); m_u32(m, a->hp);
        m_u32(m, a->max_hp); m_u32(m, a->zone); m_u32(m, a->flags);
        m_bytes(m, a->id, strlen(a->id) + 1);
    }
}

int net_auth_send(const AuthFrame *f)
{
    if (!s_authority || s_role != NET_HOST || f->players != s_start.num_players || f->units > AUTH_UNITS)
        return 0;
    Msg m;
    auth_encode(&m, f);
    broadcast(&m);
    flush_all();
    free(m.d);
    return !net_error();
}

static int auth_receive(Rd *r)
{
    if (auth_received - auth_consumed >= AUTH_RING)
        return 0;
    AuthFrame *f = &auth_frames[auth_received % AUTH_RING];
    f->tick = r_u32(r);
    f->act = r_u32(r);
    f->players = r_u32(r);
    f->units = r_u32(r);
    f->drops = r_u32(r);
    if (r->bad || f->tick != auth_received || f->players != s_start.num_players ||
        f->players > MAX_PLAYERS || f->units > AUTH_UNITS)
        return 0;
    for (unsigned i = 0; i < f->players; i++) {
        AuthPlayer *a = &f->player[i];
        a->x = r_u32(r); a->y = r_u32(r); a->hp = r_u32(r);
        a->mana = r_u32(r); a->cls = r_u32(r); a->level = r_u32(r);
    }
    for (unsigned i = 0; i < f->units; i++) {
        AuthUnit *a = &f->unit[i];
        a->x = r_u32(r); a->y = r_u32(r); a->hp = r_u32(r);
        a->max_hp = r_u32(r); a->zone = r_u32(r); a->flags = r_u32(r);
        if (r->bad)
            return 0;
        size_t left = r->len - r->pos;
        const uint8_t *start = r->d + r->pos;
        const uint8_t *end = memchr(start, 0, left < AUTH_ID ? left : AUTH_ID);
        if (!end)
            return 0;
        size_t n = (size_t)(end - start) + 1;
        memcpy(a->id, start, n);
        r->pos += n;
    }
    if (r->bad || r->pos != r->len)
        return 0;
    auth_received++;
    return 1;
}

int net_auth_take(uint32_t tick, AuthFrame *f)
{
    if (tick != auth_consumed || auth_received == auth_consumed)
        return 0;
    const AuthFrame *src = &auth_frames[auth_consumed % AUTH_RING];
    memcpy(f, src, offsetof(AuthFrame, unit) + src->units * sizeof(AuthUnit));
    auth_consumed++;
    return 1;
}
