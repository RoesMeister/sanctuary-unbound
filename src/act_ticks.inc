static int recovery_test;
void game_test_recovery(void) { recovery_test = 1; }

/* Other worlds temporarily replace absent players with off-map placeholders.
   Never feed those to the mixer, especially before local footsteps fire. */
static int world_listeners(int slot)
{
    float x[MAX_LOCAL], y[MAX_LOCAL];
    int count = 0;
    for (int k = 0; k < s_num_local; ++k) {
        int i = s_local[k];
        if (s_pl[i].net_departed || (slot >= 0 && player_world[i] != slot)) continue;
        x[count] = s_pl[i].x;
        y[count++] = s_pl[i].y;
    }
    if (count) audio_listeners(count,x,y);
    return count;
}

static int tick_worlds(const InputState *in)
{
    if (s_net_local && s_ticks == 10 && s_num_players >= 2 && recovery_test)
        travel_request(&s_pl[1], 5, -1);
    unsigned occupied = 0;
    for (int i=0; i<s_num_players; i++)
        if (!s_pl[i].net_departed) occupied |= 1u << player_world[i];
    for (int slot=0; slot<ACT_SLOTS; slot++) {
        if (!(occupied & (1u << slot))) continue;
        game_act_slot = slot;
        audio_remote_world(!world_listeners(slot));
        unsigned away = hide_other_worlds();
        tick_active_world(in);
        restore_other_worlds(away);
        audio_remote_world(0);
    }
    unsigned before_travel = occupied;
    travel_work = 0;
    for (int i=0; i<s_num_players; ++i)
        if (travel_to[i]) travel_commit(i);
    occupied = 0;
    for (int i=0; i<s_num_players; ++i)
        if (!s_pl[i].net_departed) occupied |= 1u << player_world[i];
    for (int i=0; i<s_num_players; ++i)
        if (travel_to[i])
            for (int slot=0; slot<ACT_SLOTS; ++slot)
                if (act_s_act[slot] == travel_to[i]) occupied |= 1u << slot;
    if ((before_travel & 1u) && !(occupied & 1u)) {
        /* Retain the starting town but not its now-empty wilderness. */
        game_act_slot = 0;
        unsigned away = hide_other_worlds();
        zones_unload_all();
        restore_other_worlds(away);
    }
    for (int slot=1; slot<ACT_SLOTS; ++slot) {
        if ((live_worlds & ~occupied) & (1u << slot)) {
            game_act_slot = slot;
            unsigned away = hide_other_worlds();
            release_world();
            restore_other_worlds(away);
        }
    }
    ++s_ticks;
    if (s_ticks % (AUTOSAVE_SECONDS*TICK_RATE) == 0) {
        for (int k=0; k<s_num_local; ++k) {
            int i = s_local[k];
            game_act_slot = player_world[i];
            if (!s_pl[i].net_departed) write_checkpoint(&s_pl[i],1);
        }
    }
    game_act_slot = player_world[s_local[0]];
    world_listeners(-1);
    return GAME_CONTINUE;
}
