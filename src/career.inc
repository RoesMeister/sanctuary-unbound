/* One read-only preview. Never load a save into a live player to inspect it. */
static Player *s_preview_stats;
static int s_preview_diff;
enum { PHOTO_W = 564, PHOTO_H = 285 };
static uint8_t *s_death_photo;
static int s_photo_checked;

/* Only the scene portion of our indexed 800x1200 memorial, with the menu palette.
   Keep the preview in memory only while inspecting this character. */
static void load_death_photo(const Player *p)
{
    if (s_photo_checked || !p->fatal_time || !p->photo_id) return;
    s_photo_checked = 1;
    char path[200];
    memorial_path(p, path, sizeof path);
    SDL_Surface *card = SDL_LoadBMP(path);
    if (!card) return;
    if (card->w == 800 && card->h == 1200 && card->format->BytesPerPixel == 1 &&
        card->format->palette && card->format->palette->ncolors == 256) {
        uint8_t lut[256];
        for (int i = 0; i < 256; i++) {
            SDL_Color c = card->format->palette->colors[i];
            int best = INT_MAX;
            for (int j = 1; j < 256; j++) {
                int rgb = g_fb.pal[j];
                int dr = c.r - ((rgb >> 16) & 255), dg = c.g - ((rgb >> 8) & 255), db = c.b - (rgb & 255);
                int error = dr * dr + dg * dg + db * db;
                if (error < best) { best = error; lut[i] = (uint8_t)j; }
            }
        }
        s_death_photo = malloc(PHOTO_W * PHOTO_H);
        if (s_death_photo)
            for (int y = 0; y < PHOTO_H; y++) {
                const uint8_t *row = (uint8_t *)card->pixels + (88 + y * 4 / 3) * card->pitch + 24;
                for (int x = 0; x < PHOTO_W; x++)
                    s_death_photo[y * PHOTO_W + x] = lut[row[x * 4 / 3]];
            }
    }
    SDL_FreeSurface(card);
}

void game_stats_close(void)
{
    free(s_death_photo);
    s_death_photo = NULL;
    s_photo_checked = 0;
    free(s_preview_stats);
    s_preview_stats = NULL;
}

int game_stats_open(int slot)
{
    SlotInfo info;
    char path[300];
    int damaged;
    game_stats_close();
    if (!game_slot_info(slot, &info) || !save_path(slot, path, sizeof path))
        return 0;
    Player *p = calloc(1, sizeof *p);
    if (!p) return 0;
    FILE *f = open_latest_checkpoint(path, &damaged);
    if (!f) { free(p); return 0; }
    p->cls = info.cls;
    p->slot = slot;
    p->level_num = p->act = p->act_max = p->act_top = 1;
    p->aura = p->attack_skill = p->form_skill = p->spirit_skill = p->bind_unit = -1;
    p->hp_base = s_classes[p->cls].life;
    p->mana_base = s_classes[p->cls].mana;
    s_preview_diff = info.fallen && (unsigned)info.death_diff < 3 ? info.death_diff : info.last_diff;
    int old_diff = s_diff, old_eco = s_eco;
    s_diff = s_preview_diff;
    s_eco = 0;
    int ok = load_character_from(f, p, path);
    if (ok) {
        p->fallen = info.fallen;
        p->hardcore = info.hardcore;
        p->kills = info.kills;
        p->level_num = info.level > 0 && info.level <= 99 ? info.level : p->level_num;
        if (p->fallen && !p->deaths) p->deaths = 1;
        refresh_stats(p);
    }
    s_diff = old_diff;
    s_eco = old_eco;
    if (!ok) { free(p); return 0; }
    s_preview_stats = p;
    return 1;
}

void game_stats_draw(int page)
{
    const Player *p = s_preview_stats;
    if (!p) return;
    int w = SCREEN_W - 80;
    char line[256];
    uint8_t gold = COL(R_GOLD, 15), white = COL(R_GRAY, 15);
    ui_dark_box(22, 18, SCREEN_W - 44, 558);
    draw_frame(22, 18, SCREEN_W - 44, 558, COL(R_GOLD, 9));
    snprintf(line, sizeof line, "%s   /   %s   /   %s %d   /   %s", p->name[0] ? p->name : "-", game_class_name(p->cls),
             str_get("strchrlvl"), p->level_num, tr(k_diff_names[s_preview_diff]));
    text_in(40, 28, w, 34, line, 2, gold);
    const char *titles[] = {tr("Personaje"), tr("Lifetime statistics"), tr("Death history")};
    for (int i = 0; i < 3; i++) {
        int x = 40 + i * w / 3;
        text_in(x, 71, w / 3, 29, titles[i], 2, i == page ? gold : white);
        if (i == page) fb_hline(x + 4, x + w / 3 - 4, 102, gold);
    }
    if (page == 0) {
        int old_penalty = s_dl_resist, old_floor = s_dl_res_floor;
        s_dl_resist = units_preview_difficulty(s_preview_diff, "ResistPenalty", 0);
        s_dl_res_floor = units_preview_difficulty(s_preview_diff, "ResistFloor", -100);
        career_attributes(p, 40, 112, w, 0);
        s_dl_resist = old_penalty;
        s_dl_res_floor = old_floor;
        fb_hline(40, 39 + w, 324, COL(R_GOLD, 8));
        career_gear(p, 40, 334, w, 39);
    } else if (page == 1) {
        unsigned seconds = p->played_ticks / TICK_RATE;
        const char *headings[] = {tr("Monsters killed"), tr("Time played"), tr("Distance traveled")};
        for (int i = 0; i < 3; i++) {
            int x = 40 + i * w / 3;
            text_in(x, 120, w / 3, 26, headings[i], 2, gold);
            if (!i)
                snprintf(line, sizeof line, "%u", p->kills);
            else if (i == 1)
                snprintf(line, sizeof line, "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
            else if (p->distance_mm < 1000000)
                snprintf(line, sizeof line, "%llu m", p->distance_mm / 1000);
            else
                snprintf(line, sizeof line, "%llu.%02llu km", p->distance_mm / 1000000, p->distance_mm / 10000 % 100);
            text_in(x, 150, w / 3, 44, line, 4, gold);
        }
        fb_hline(40, 39 + w, 207, COL(R_GOLD, 8));
        const char *labels[] = {tr("Boss kills"), tr("Deaths"), tr("Oro"), tr("Pociones")};
        unsigned long long values[] = {p->boss_kills, p->deaths, p->gold_found, p->potions_used};
        for (int i = 0; i < 4; i++) {
            snprintf(line, sizeof line, "%s   %llu", labels[i], values[i]);
            text_in(40 + (i % 2) * w / 2, 215 + 40 * (i / 2), w / 2, 34, line, 2, gold);
        }
        for (int i = 0; i < 2; i++) {
            int amount = i ? p->peak_survived : p->peak_attack;
            snprintf(line, sizeof line, "%d   /   %s", amount, i ? p->peak_source : p->peak_enemy);
            text_in(40, 310 + 94 * i, w, 31, tr(i ? "Biggest hit survived" : "Biggest hit dealt"), 2, gold);
            text_in(40, 344 + 94 * i, w, 31, amount ? line : "-", 2, white);
        }
    } else {
        if (p->fallen && p->hardcore && p->fatal_time) {
            load_death_photo(p);
            int x = (SCREEN_W - PHOTO_W) / 2;
            if (s_death_photo) {
                draw_frame(x - 2, 114, PHOTO_W + 4, PHOTO_H + 4, gold);
                fb_blit(s_death_photo, PHOTO_W, PHOTO_H, x, 116);
            }
            int y = s_death_photo ? 407 : 215;
            snprintf(line, sizeof line, "%s   /   %s   /   %s %d", tr("Hardcore Memorial"),
                     p->history[0].area, str_get("strchrlvl"), p->level_num);
            text_in(40, y, w, 27, line, 2, gold);
            fatal_caption(p, line, sizeof line);
            text_in(40, y + 29, w, 30, line, 2, white);
            fatal_date(p, line, sizeof line);
            text_in(40, y + 60, w, 26, line, 2, gold);
            snprintf(line, sizeof line, "%s: %u", tr("Life lost in last 5 seconds"), p->final_loss);
            text_in(40, y + 89, w, 26, line, 2, white);
        } else {
            snprintf(line, sizeof line, "%s   /   %s %u", tr(p->fallen ? "Hardcore Memorial" : p->hardcore ? "Hardcore" : "Softcore"), tr("Deaths"), p->deaths);
            text_in(40, 113, w, 30, line, 2, gold);
            for (int i = 0; i < 5 && p->history[i].level; i++) {
                int y = 158 + 74 * i;
                snprintf(line, sizeof line, "%s   /   %s %d   /   %s", tr(k_diff_names[p->history[i].diff]),
                         str_get("strchrlvl"), p->history[i].level, p->history[i].area);
                text_in(40, y, w, 28, line, 2, gold);
                snprintf(line, sizeof line, "%s: %s   /   %s: %u", tr("Killed by"), p->history[i].source,
                         tr("Life lost in last 5 seconds"), p->history[i].loss);
                text_in(40, y + 29, w, 28, line, 2, white);
            }
            if (!p->history[0].level) text_in(40, 254, w, 32, "-", 2, white);
        }
    }
    text_in(40, 536, w, 28, tr("Left / Right: Tabs     B: Back"), 2, white);
}
