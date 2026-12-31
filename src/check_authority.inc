/* Independent field trace. The test driver compares both streams exactly. */
static void auth_trace(const AuthFrame *f)
{
    printf("AUTH %u %u %u %u %u", f->tick, f->act, f->players, f->units, f->drops);
    for (unsigned i = 0; i < f->players; ++i) {
        const AuthPlayer *p = &f->player[i];
        printf(" P%u:%x,%x,%u,%u,%u,%u", i, p->x,p->y,p->hp,p->mana,p->cls,p->level);
    }
    for (unsigned i = 0; i < f->units; ++i) {
        const AuthUnit *u = &f->unit[i];
        printf(" U%u:%s,%x,%x,%u,%u,%u,%u", i,u->id,u->x,u->y,u->hp,u->max_hp,u->zone,u->flags);
    }
    puts("");
}

static int check_authority(const Options *o)
{
    if (o->players != 1 || (!getenv("D2_NET_HOST") && !getenv("D2_NET_JOIN")) ||
        getenv("D2_NET_SLOTS") || !getenv("D2_SAVE_DIR"))
        return 2;
    net_auth_begin();
    if (net_test_begin(1) != 2 || !game_check_start(2, 1, 0, 0))
        return 3;
    int host = net_role() == NET_HOST;
    static AuthFrame frame;
    for (uint32_t t = 0; t < 800; ++t) {
        if (host) {
            InputState in = {0};
            if (game_test_walk(&in, 0, t) < 0 || net_step(&in, t, 1, 1) != 1 ||
                !game_auth_capture(&frame, t) || !net_auth_send(&frame))
                return 4;
        } else {
            PlayerInput cmd = {0};
            if (t >= 10 && t < 22)
                cmd.move_x = 1.0f;
            net_send_input(t + NET_DELAY, &cmd, 1);
            uint32_t start = SDL_GetTicks();
            for (;;) {
                net_poll();
                if (net_auth_take(t, &frame))
                    break;
                if (net_error() || SDL_GetTicks() - start > 10000)
                    return 5;
                SDL_Delay(1);
            }
        }
        auth_trace(&frame);
    }
    return 0;
}
