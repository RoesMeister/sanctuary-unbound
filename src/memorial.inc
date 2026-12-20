static void attribute_line(int x, int y, int w, int h, const char *text, int scale, uint8_t color)
{
    char cut[160];
    scale = font_fit(text, scale, w - 2);
    text = font_shorten(text, scale, w - 2, cut, sizeof cut);
    font_draw_output(x + w / 2, y + (h - font_height(scale)) / 2, text, scale, color, 1);
}

static void career_attributes(const Player *p, int x, int y, int width, int step)
{
    char line[256];
    uint8_t gold = COL(R_GOLD, 14), white = COL(R_GRAY, 15);
    attribute_line(x, y + 0, width / 2 - 6, step ? step : 26, tr("Base / Bonus / Total"), 2, gold);
    int total[] = { player_str(p), player_dex(p), player_vit(p), player_energy(p) };
    int stat[] = { STAT_STR, STAT_DEX, STAT_VIT, STAT_ENERGY };
    for (int i = 0; i < 4; i++) {
        int bonus = p->bonus[stat[i]];
        snprintf(line, sizeof line, "%s   %d / %+d / %d", str_get(k_attr_keys[i]), total[i] - bonus, bonus, total[i]);
        attribute_line(x, y + (step ? step * (i + 1) : 32 + 28 * i), width / 2 - 6, step ? step : 26, line, 2, white);
    }
    int lo, hi;
    player_damage(p, &lo, &hi);
    snprintf(line, sizeof line, tr("Vida %d   Defensa %d   Daño %d-%d"), p->hp_max, player_defense(p), lo, hi);
    attribute_line(x, y + (step ? 5 * step : 152), width / 2 - 6, step ? step : 24, line, 2, white);
    snprintf(line, sizeof line, "Mana %d   /   FHR %d%%   /   FCR %d%%", p->mana_max, p->bonus[STAT_FHR], p->bonus[STAT_FCR]);
    attribute_line(x, y + (step ? 6 * step : 182), width / 2 - 6, step ? step : 24, line, 2, white);
    static const char *const res[] = {"Res. al fuego", "Res. al frío", "Res. al rayo", "Res. al veneno"};
    snprintf(line, sizeof line, "MF %d%%   /   GF %d%%   /   IAS %d%%", p->bonus[STAT_MAGIC_FIND], p->bonus[STAT_GOLD_PCT], p->bonus[STAT_IAS]);
    attribute_line(x + width / 2 + 6, y + 0, width / 2 - 6, step ? step : 26, line, 2, gold);
    for (int i = 0; i < 4; i++) {
        snprintf(line, sizeof line, "%s   %d%%", tr(res[i]), player_resist(p, i));
        attribute_line(x + width / 2 + 6, y + (step ? step * (i + 1) : 32 + 28 * i), width / 2 - 6, step ? step : 26, line, 2, white);
    }
    snprintf(line, sizeof line, "LL %d%%   /   ML %d%%", p->bonus[STAT_LIFESTEAL], p->bonus[STAT_MANASTEAL]);
    attribute_line(x + width / 2 + 6, y + (step ? 5 * step : 152), width / 2 - 6, step ? step : 24, line, 2, white);
}

static void career_gear(const Player *p, int left, int top, int width, int step)
{
    char line[256];
    for (int i = 0; i < SLOT_COUNT; i++) {
        const Item *item = &p->equip[i];
        int x = left + (i % 2) * (width / 2), y = top + (i / 2) * step;
        if (item->type) {
            items_draw_icon(item->type, x, y, 36);
            items_label(item, line, sizeof line);
            text_in(x + 40, y, width / 2 - 46, 36, line, 2, items_label_color(item));
        }
    }
}

static void memorial_path(const Player *p, char *path, size_t cap)
{
    snprintf(path, cap, "screenshots/memorials/slot%d-L%d-%lld-%llu.bmp",
             p->slot, p->level_num, p->fatal_time, p->photo_id);
}

static void fatal_caption(const Player *p, char *line, size_t cap)
{
    if (p->fatal_damage > 0 && *p->fatal_attack)
        snprintf(line, cap, tr("%s hit %s with %s for %d damage."), p->fatal_source,
                 *p->name ? p->name : game_class_name(p->cls), p->fatal_attack, p->fatal_damage);
    else
        snprintf(line, cap, "%s: %s", tr("Killed by"), *p->fatal_source ? p->fatal_source : "?");
}

static void fatal_date(const Player *p, char *line, size_t cap)
{
    time_t when = (time_t)p->fatal_time;
    struct tm *date = when > 0 ? localtime(&when) : NULL;
    if (!date || !strftime(line, cap, "%Y-%m-%d   %H:%M", date))
        line[0] = 0;
}

/* Local-only render work, after the Hardcore marker and character save. */
static void draw_memorial(void *context)
{
    const Player *p = context;
    uint8_t gold = COL(R_GOLD, 14), white = COL(R_GRAY, 15);
    char line[256];
    draw_frame(8, 8, 784, 1184, gold);
    draw_frame(12, 12, 776, 1176, COL(R_GOLD, 7));
    text_in(24, 21, 752, 28, tr("Hardcore Memorial"), 3, gold);
    snprintf(line, sizeof line, "%s   /   %s   /   %s %d", p->name[0] ? p->name : "—",
             game_class_name(p->cls), str_get("strchrlvl"), p->level_num);
    text_in(24, 52, 752, 26, line, 2, white);
    fb_hline(24, 775, 82, gold);
    fb_hline(24, 775, 474, gold);
    unsigned minutes = p->played_ticks / TICK_RATE / 60;
    snprintf(line, sizeof line, tr("%s / Act %d / Kills %u / %u:%02u"),
             tr(k_diff_names[p->death_diff]), p->death_act, p->kills, minutes / 60, minutes % 60);
    text_in(24, 483, 752, 26, line, 2, gold);
    fatal_caption(p, line, sizeof line);
    text_in(24, 512, 752, 26, line, 2, white);
    snprintf(line, sizeof line, "%s   /   %s: %u", p->history[0].area, tr("Life lost in last 5 seconds"), p->final_loss);
    text_in(24, 541, 752, 25, line, 2, white);
    for (int i = 0; i < 2; i++) {
        int x = 26 + 380 * i;
        text_in(x, 579, 368, 24, tr(i ? "Biggest hit survived" : "Biggest hit dealt"), 2, gold);
        int amount = i ? p->peak_survived : p->peak_attack;
        snprintf(line, sizeof line, "%d   /   %s", amount, i ? p->peak_source : p->peak_enemy);
        text_in(x, 606, 368, 25, amount ? line : "-", 2, white);
    }
    fb_hline(24, 775, 643, gold);
    career_attributes(p, 24, 654, 752, 0);
    fatal_date(p, line, sizeof line);
    if (*line)
        text_in(406, 836, 368, 24, line, 2, gold);
    fb_hline(24, 775, 875, gold);
    text_in(24, 886, 752, 26, tr("Final equipment"), 2, gold);
    career_gear(p, 28, 928, 752, 49);
}

static int memorial_waiting(void)
{
    for (int i = 0; i < s_num_players; i++)
        if (s_pl[i].memorial_pending)
            return 1;
    return 0;
}

static void save_memorials(void)
{
    for (int i = 0; i < s_num_players; i++) {
        Player *p = &s_pl[i];
        if (!p->memorial_pending)
            continue;
        p->memorial_pending = 0;
        char path[200];
        memorial_path(p, path, sizeof path);
        if (compat_mkdir("screenshots") || compat_mkdir("screenshots/memorials") ||
            video_memorial(path, draw_memorial, p))
            fprintf(stderr, "Hardcore memorial failed: %s\n", path);
    }
}
