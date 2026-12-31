/* Slot zero holds the starting world. Other slots are assigned in roster
   order, never according to which screen is rendering. No worker selects
   a world. Changing the selector must not affect random draws or LAN input. */
static unsigned preparing_town, travel_work;
static Player away_players[MAX_PLAYERS];
static unsigned hide_other_worlds(void)
{
    unsigned mask = 0;
    for (int i = 0; i < s_num_players; i++) {
        if (player_world[i] == game_act_slot || s_pl[i].net_departed) continue;
        mask |= 1u << i;
        Player *p = &s_pl[i];
        away_players[i] = *p;
        /* Keep stable player indices for owners and input. Inactive seats
           have no save slot, target, followers or combat presence here. */
        memset(p, 0, sizeof *p);
        p->net_departed = 1;
        p->state = PS_DEAD;
        p->x = p->y = p->prev_x = p->prev_y = -10000;
        p->merc_unit = p->valk_unit = p->sent_unit = p->shadow_unit = -1;
        p->target = p->cast_target = p->dialog_npc = -1;
        p->cls = away_players[i].cls;
        /* World progression still comes from the session's original host. */
        for (size_t j=0; j<sizeof k_host_quest_fields / sizeof *k_host_quest_fields; ++j) {
            size_t off = k_host_quest_fields[j];
            memcpy((char *)p + off, (char *)&away_players[i] + off, sizeof(int));
        }
        p->hp_max = p->mana_max = p->level_num = 1;
    }
    return mask;
}

static void restore_other_worlds(unsigned mask)
{
    for (int i = 0; i < s_num_players; ++i)
        if (mask & (1u << i)) s_pl[i] = away_players[i];
}

static void travel_request(Player *p, int act, int wp)
{
    int i = (int)(p - s_pl);
    if ((unsigned)i >= (unsigned)s_num_players || p->net_departed || act < 1 || act > 5) return;
    if (s_num_players == 1 && !s_net_local) {
        act_switch(act);
        return;
    }
    if (travel_to[i]) return;
    travel_to[i] = act;
    travel_wp[i] = wp;
}

static void release_world(void)
{
    s_tz_herald = -1;
    s_tz_herald_ticks = 0;
    s_act_leaving = 1;
    zones_unload_all();
    s_act_leaving = 0;
    units_reset_game(s_world_seed);
    items_ground_clear();
    missiles_clear();
    overlays_clear();
    bossfx_clear();
    skillfx_clear();
    automap_free_world();
    map_free(&s_map);
    preparing_town &= ~(1u << game_act_slot);
    live_worlds &= ~(1u << game_act_slot);
}

static void travel_reset(void)
{
    for (int slot = 1; slot < ACT_SLOTS; ++slot) {
        if (!(live_worlds & (1u << slot))) continue;
        game_act_slot = slot;
        release_world();
    }
    game_act_slot = 0;
    live_worlds = 1;
    preparing_town = travel_work = 0;
    memset(player_world, 0, sizeof player_world);
    memset(travel_to, 0, sizeof travel_to);
}

static int open_destination(int act)
{
    for (int slot = 0; slot < ACT_SLOTS; ++slot)
        if ((live_worlds & (1u << slot)) && act_s_act[slot] == act) return slot;
    int slot = 1;
    while (slot < ACT_SLOTS && (live_worlds & (1u << slot))) ++slot;
    if (slot == ACT_SLOTS) return -1;
    game_act_slot = slot;
    units_reset_game(s_world_seed);
    units_local_zones(s_net_local ? 0 : UINT64_MAX);
    s_zb_zone = s_zb_wait_zone = -1;
    s_shown_target = -1;
    s_shown_ticks = 0;
    s_quest_ticks = 0;
    s_nomem = 0;
    memset(s_omem_hash, 0, sizeof s_omem_hash);
    memset(s_oev, 0, sizeof s_oev);
    if (layout_act_map(act) != 0) {
        release_world();
        return -1;
    }
    preparing_town |= 1u << slot;
    live_worlds |= 1u << slot;
    return slot;
}

/* Only advance unoccupied maps here. A fixed amount of work per tick
   keeps slower peers and replay on exactly the same simulation timeline. */
static int prepare_destination(int slot, int wp)
{
    unsigned bit = 1u << slot;
    if (travel_work & bit) return 0;
    game_act_slot = slot;
    int z = 0;
    if (!(preparing_town & bit)) {
        if (wp < 0 || wp >= WP_MAX || wp_act(wp) != s_act) return 1;
        z = world_waypoint_zone(wp);
        if (z <= 0 || (world_zone_loaded(z) && s_zb_zone != z)) return 1;
        for (int j=0; j<s_num_players; ++j)
            if (!s_pl[j].net_departed && player_world[j] == slot) return 1;
    }
    travel_work |= bit;
    unsigned away = hide_other_worlds();
    int result;
    if (s_zb_zone >= 0 && s_zb_zone != z) {
        result = zone_build(s_zb_zone, ZONE_BUDGET) < 0 ? -1 : 0;
    } else {
        /* A distant waypoint can take dozens of tiny population steps.
           Batch within one stage only, never combine a map stamp with
           actor creation. Fixed counts keep replay deterministic. */
        int stage = s_zb_zone < 0 ? ZB_MAP : s_zb_stage;
        int steps = !z ? 1 : stage == ZB_MAP ? 2 : 4;
        do {
            result = zone_build(z, ZONE_BUDGET);
        } while (!result && s_zb_stage == stage && --steps);
    }
    if (result > 0 && !z) {
        locate_act_town();
        preparing_town &= ~bit;
        result = 0;
    }
    restore_other_worlds(away);
    return result;
}

/* Commit travel only after every occupied map has had its tick. A traveller
   cannot move twice in one frame, even when both ends are occupied. */
static void travel_commit(int i)
{
    Player *p = &s_pl[i];
    int act = travel_to[i], wp = travel_wp[i], from = player_world[i];
    travel_to[i] = 0;
    if (p->net_departed || p->state >= PS_DYING || p->act == act) return;
    int to = open_destination(act);
    int ready = to < 0 ? -1 : prepare_destination(to, wp);
    game_act_slot = from;
    if (!ready) {
        travel_to[i] = act;
        return;
    }
    if (ready < 0) {
        fprintf(stderr, "Travel cancelled: cannot load Act %d\n", act);
        return;
    }
    close_ui(p);
    p->inv_open = p->wp_open = p->map_open = p->ground_choice = 0;
    p->loot_walk_until = 0;
    tp_close(i);
    sorc_clear(p);
    pal_clear(p);
    nec_clear(p);
    ass_clear(p);
    dru_clear(p);
    war_clear(p);
    if (p->valk_unit >= 0) units_pet_remove(p->valk_unit);
    p->valk_unit = -1;
    if (units_merc_alive(p->merc_unit)) {
        int max_hp;
        units_merc_health(p->merc_unit, &p->merc_hp, &max_hp);
        units_remove(p->merc_unit);
    }
    p->merc_unit = p->target = p->cast_target = -1;
    p->level = NULL;
    player_world[i] = game_act_slot = to;
    unsigned away = hide_other_worlds();
    enter_act_town(p, i);
    waypoints_find();
    waypoints_light();
    if (wp >= 0 && wp < WP_MAX && wp_act(wp) == act) {
        int z = world_waypoint_zone(wp);
        if (z >= 0 && zone_load(z) == 0 && s_wp_unit[wp] >= 0) {
            float x, y;
            units_position(s_wp_unit[wp], 1.0f, &x, &y);
            x += 2; y += 2;
            find_free_spot(&x, &y);
            p->prev_x = p->x = x;
            p->prev_y = p->y = y;
            p->level = world_level_at(x,y);
        }
    }
    save_character(p);
    restore_other_worlds(away);
    printf("Travel: player %d entered Act %d at tick %u\n",i+1,act,s_ticks);
}
