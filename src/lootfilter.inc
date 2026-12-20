/* Local display and pickup rules. Network simulation never uses these rules. */
enum { LOOT_PROFILES = 3, LOOT_RULES = 12 };
enum { LF_OFF, LF_SHOW, LF_HIDE, LF_HIGHLIGHT };
enum {
    LF_ANY, LF_WEAPON, LF_ARMOR, LF_JEWELRY, LF_CHARM, LF_RUNE, LF_GEM,
    LF_JEWEL, LF_POTION, LF_REJUV, LF_KEY, LF_SCROLL, LF_AMMO, LF_GOLD, LF_MATERIAL,
};
static const char *const k_loot_modes[] = { "off", "show", "hide", "highlight" };
static const char *const k_loot_categories[] = {
    "any", "weapon", "armor", "jewelry", "charm", "rune", "gem", "jewel",
    "potion", "rejuvenation", "key", "scroll", "ammo", "gold", "material",
};
static const char *const k_loot_rarities[] = {
    "any", "normal", "magic", "rare", "set", "unique", "runeword", "superior", "low", "crafted",
};
static const char *const k_loot_tiers[] = { "any", "normal", "exceptional", "elite" };
static const char *const k_loot_stacks[] = { "any", "stackable", "multiple", "fits" };
static const char *const k_loot_sockets[] = { "any", "0", "1", "2", "3", "4", "5", "6" };

#define LOOT_CHOICES(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    int action, category, rarity, tier, sockets, stack, min_amount;
    char code[5];
} LootRule;

typedef struct {
    int enabled, autopick, hidden, text_size, combat, active, show_socketed;
    int beams, cues;
    LootRule rules[LOOT_RULES];
} LootProfile;

static LootProfile s_loot_profiles[MAX_PLAYERS];
static int s_loot_rule_row;

static LootProfile *loot_for(const Player *p)
{
    return &s_loot_profiles[p - s_pl];
}

static int loot_choice(const char *token, const char *const *options, int count)
{
    for (int i = 0; i < count; i++)
        if (!strcmp(token, options[i]))
            return i;
    return -1;
}

static int loot_profile_path(int slot, int profile, char *out, size_t cap)
{
    if (!s_save_dir[0] || slot < 1 || slot > SAVE_SLOTS || s_demo)
        return 0;
    char dir[320];
    snprintf(dir, sizeof dir, "%s/loot-filters", s_save_dir);
    if (compat_mkdir(dir) != 0)
        return 0;
    int n = profile < 0 ? snprintf(out, cap, "%s/slot%d-active.txt", dir, slot)
                        : snprintf(out, cap, "%s/slot%d-profile%d.txt", dir, slot, profile + 1);
    return n >= 0 && (size_t)n < cap;
}

static void loot_profile_save(const Player *p, int active_only)
{
    const LootProfile *profile = loot_for(p);
    char path[384], pending[400];
    if (!loot_profile_path(p->slot, active_only ? -1 : profile->active, path, sizeof path))
        return;
    snprintf(pending, sizeof pending, "%s.tmp", path);
    FILE *f = fopen(pending, "w");
    if (!f)
        return;
    if (active_only) {
        fprintf(f, "%d\n", profile->active + 1);
    } else {
        fprintf(f, "# Diablo II Reimagined loot filter. First matching rule wins.\n"
                   "# Copy to another slot/profile or paste rule lines from another Reimagined filter.\n"
                   "# Auto pickup: gold=1, potion top-up=2, scroll top-up=4, key top-up=8, quest items=16.\n"
                   "enabled %d\nauto_pickup %d\nhide_rarities %d\ntext_size %d\nhide_in_combat %d\nalways_show_socketed %d\n",
                profile->enabled, profile->autopick, profile->hidden, profile->text_size, profile->combat, profile->show_socketed);
        fprintf(f, "loot_beams %d\nloot_cues %d\n", profile->beams, profile->cues);
        for (int i = 0; i < LOOT_RULES; i++) {
            const LootRule *r = &profile->rules[i];
            if (!r->action && !r->category && !r->rarity && !r->tier && !r->sockets &&
                !r->stack && !r->min_amount && !r->code[0])
                continue;
            fprintf(f, "%s category=%s rarity=%s tier=%s sockets=%s stack=%s code=%s min=%d\n",
                    k_loot_modes[r->action], k_loot_categories[r->category], k_loot_rarities[r->rarity],
                    k_loot_tiers[r->tier], k_loot_sockets[r->sockets], k_loot_stacks[r->stack],
                    r->code[0] ? r->code : "*", r->min_amount);
        }
    }
    int ok = !ferror(f);
    if (fclose(f) == 0 && ok && compat_replace(pending, path) == 0)
        return;
    remove(pending);
}

static int loot_read_rule(char *line, LootRule *rule)
{
    const char *seps = " \t\r\n";
    char *token = strtok(line, seps);
    if (!token)
        return 0;
    int action = loot_choice(token, k_loot_modes, LOOT_CHOICES(k_loot_modes));
    if (action < 0)
        return 0;
    LootRule parsed = { .action = action };
    while ((token = strtok(NULL, seps)) != NULL && token[0] != '#') {
        char *value = strchr(token, '=');
        if (!value)
            return 0;
        *value++ = '\0';
        int field = -1;
        if (!strcmp(token, "category"))
            field = parsed.category = loot_choice(value, k_loot_categories, LOOT_CHOICES(k_loot_categories));
        else if (!strcmp(token, "rarity"))
            field = parsed.rarity = loot_choice(value, k_loot_rarities, LOOT_CHOICES(k_loot_rarities));
        else if (!strcmp(token, "tier"))
            field = parsed.tier = loot_choice(value, k_loot_tiers, LOOT_CHOICES(k_loot_tiers));
        else if (!strcmp(token, "sockets"))
            field = parsed.sockets = loot_choice(value, k_loot_sockets, LOOT_CHOICES(k_loot_sockets));
        else if (!strcmp(token, "stack"))
            field = parsed.stack = loot_choice(value, k_loot_stacks, LOOT_CHOICES(k_loot_stacks));
        else if (!strcmp(token, "min")) {
            char *end;
            long amount = strtol(value, &end, 10);
            if (end != value && !*end && amount >= 0 && amount <= 100000000)
                field = parsed.min_amount = (int)amount;
        } else if (!strcmp(token, "code") && (!strcmp(value, "*") || items_find(value))) {
            if (strcmp(value, "*"))
                snprintf(parsed.code, sizeof parsed.code, "%.4s", value);
            field = 0;
        }
        if (field < 0)
            return 0;
    }
    *rule = parsed;
    return 1;
}

static void loot_profile_load(Player *p, int active)
{
    LootProfile *profile = loot_for(p);
    *profile = (LootProfile){ .enabled = 1, .beams = 1, .autopick = s_auto_loot, .hidden = s_hidden_quality,
                              .text_size = s_loot_text, .combat = s_hide_combat_loot };
    char path[384];
    if (active < 0 && loot_profile_path(p->slot, -1, path, sizeof path)) {
        FILE *f = fopen(path, "r");
        int saved = 0;
        if (f) {
            fscanf(f, "%d", &saved);
            fclose(f);
        }
        active = saved - 1;
    }
    profile->active = active >= 0 && active < LOOT_PROFILES ? active : 0;
    if (!loot_profile_path(p->slot, profile->active, path, sizeof path))
        return;
    FILE *f = fopen(path, "r");
    if (!f) {
        loot_profile_save(p, 0);
        return;
    }
    char line[256];
    int rules = 0, value;
    while (fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {}
            continue;
        }
        char *start = line + strspn(line, " \t");
        if (!strncmp(start, "\357\273\277", 3))
            start += 3;
        if (sscanf(start, "enabled %d", &value) == 1)
            profile->enabled = value != 0;
        else if (sscanf(start, "auto_pickup %d", &value) == 1)
            profile->autopick = value & LOOT_AUTO_MASK;
        else if (sscanf(start, "hide_rarities %d", &value) == 1)
            profile->hidden = value & 31;
        else if (sscanf(start, "text_size %d", &value) == 1)
            profile->text_size = speed_percent(value);
        else if (sscanf(start, "always_show_socketed %d", &value) == 1)
            profile->show_socketed = value != 0;
        else if (sscanf(start, "hide_in_combat %d", &value) == 1)
            profile->combat = value != 0;
        else if (sscanf(start, "loot_beams %d", &value) == 1)
            profile->beams = (unsigned)value <= 3 ? value : 1;
        else if (sscanf(start, "loot_cues %d", &value) == 1)
            profile->cues = value != 0;
        else if (rules < LOOT_RULES && loot_read_rule(start, &profile->rules[rules]))
            rules++;
    }
    fclose(f);
}

static int loot_category(const Item *it)
{
    const ItemType *t = it->type;
    const char *code = t->code;
    if (is_potion(t) || t->throw_missile)
        return t->heal_pct ? LF_REJUV : LF_POTION;
    if (t->kind == ITEM_WEAPON)
        return LF_WEAPON;
    if (t->kind == ITEM_ARMOR)
        return LF_ARMOR;
    if (t->charm)
        return LF_CHARM;
    if (t->slot == SLOT_RING1 || t->slot == SLOT_AMULET)
        return LF_JEWELRY;
    if (items_type_is(t, "rune")) return LF_RUNE;
    if (items_type_is(t, "gem")) return LF_GEM;
    if (items_type_is(t, "jewl")) return LF_JEWEL;
    if (!strcmp(code, "key")) return LF_KEY;
    if (!strcmp(code, "tsc") || !strcmp(code, "isc")) return LF_SCROLL;
    if (t->ammo) return LF_AMMO;
    if (!strcmp(code, "gld")) return LF_GOLD;
    return LF_MATERIAL;
}

static int loot_matches_stack(const Player *p, const Item *it, int mode)
{
    if (mode == 0) return 1;
    if (mode == 1) return stack_cap(it->type) > 0 || it->type->stackable;
    if (mode == 2)
        return stack_cap(it->type) > 0 ? stack_count(it) > 1 : it->type->stackable && it->amount > 1;
    for (int i = 0; i < p->bag_count; i++)
        if (stack_fits(&p->bag[i], it))
            return 1;
    return 0;
}

static int loot_display_amount(const Item *it)
{
    if (!strcmp(it->type->code, "gld") || (it->type->stackable && !stack_cap(it->type)))
        return it->amount;
    return stack_count(it);
}

static int loot_decision(const Player *p, const Item *it)
{
    const LootProfile *profile = loot_for(p);
    if (!profile->enabled || is_quest_item(it->type) || !strcmp(it->type->code, "ear"))
        return LF_SHOW;
    int potion = is_potion(it->type) || it->type->throw_missile;
    int category = -1;
    for (int i = 0; i < LOOT_RULES; i++) {
        const LootRule *r = &profile->rules[i];
        if (!r->action || (r->rarity && r->rarity != it->quality + 1) ||
            (potion && r->action == LF_HIDE && r->rarity && !r->category && !r->code[0]) ||
            (r->tier && (it->type->kind == ITEM_MISC || r->tier != it->type->tier + 1)) ||
            (r->sockets && r->sockets != it->sockets + 1) ||
            (r->code[0] && strcmp(r->code, it->type->code)) ||
            (r->min_amount && loot_display_amount(it) < r->min_amount))
            continue;
        if (r->category) {
            if (category < 0)
                category = loot_category(it);
            if (r->category != category && !(r->category == LF_POTION && category == LF_REJUV))
                continue;
        }
        if (loot_matches_stack(p, it, r->stack))
            return r->action;
    }
    if (!potion && (it->type->kind == ITEM_WEAPON || it->type->kind == ITEM_ARMOR)) {
        int quality = it->quality == QUALITY_LOW || it->quality == QUALITY_SUPERIOR ? QUALITY_NORMAL : it->quality;
        if (profile->show_socketed && it->sockets > 0)
            return LF_SHOW;
        if (quality <= QUALITY_UNIQUE && (profile->hidden & (1 << quality)))
            return LF_HIDE;
    }
    return LF_SHOW;
}

static const char *const beam_modes[] = { "OFF", "Rare+", "Magic+", "All gear" };

/* 0 = no marker. Highlight rules override rarity but never override Off. */
static int loot_beam_tier(const Item *it, int decision)
{
    if (decision == LF_HIDE) return 0;
    if (decision == LF_HIGHLIGHT || it->type->quest || is_quest_item(it->type) || !strcmp(it->type->type, "rune"))
        return 1;
    switch (it->quality) {
    case QUALITY_UNIQUE: case QUALITY_RUNEWORD: case QUALITY_SET:
    case QUALITY_CRAFTED: case QUALITY_RARE: return 1;
    case QUALITY_MAGIC: return 2;
    default: {
        int category = loot_category(it);
        return (category >= LF_WEAPON && category <= LF_JEWEL) ? 3 : 0;
    }
    }
}

/* One local alert per landing tick, even with multiple local listeners. */
static int loot_alert_priority;
static float loot_alert_x, loot_alert_y;

static void loot_landed(const Item *it, float x, float y)
{
    if (!it->type || items_type_is(it->type, "jewl") || items_type_is(it->type, "rune"))
        return;
    int priority = it->quality == QUALITY_UNIQUE ? 3 : it->quality == QUALITY_SET ? 2 : 1;
    if (priority <= loot_alert_priority) return;
    for (int k = 0; k < s_num_local; k++) {
        const Player *p = &s_pl[s_local[k]];
        float dx = p->x - x, dy = p->y - y;
        if (!loot_for(p)->cues || dx*dx + dy*dy >= 196 ||
            loot_beam_tier(it, loot_decision(p, it)) != 1) continue;
        loot_alert_priority = priority;
        loot_alert_x = x;
        loot_alert_y = y;
        break;
    }
}

/* Layered light: a fine distant tip, a bright core and a diffuse pool.
   Palette blends respect the active split viewport. No simulation RNG. */
static void draw_loot_ray(int x, int y, uint8_t color, int tier, unsigned id)
{
    unsigned phase = s_ticks + id * 17u;
    int pulse = abs((int)(phase % 48) - 24);
    int h = (tier == 1 ? 184 : tier == 2 ? 128 : 96) + (int)(id % 5) * 4;
    int glow = 36 + pulse / 3;
    y -= 5;

    for (int j = -7; j <= 7; j++) {
        int r = 24 - (j*j*3)/7;
        fb_blend_rect(x-r, y+j, 2*r+1, 1, color, BLEND_12);
        if (abs(j) <= 4) {
            int inner = 15 - j*j*3/4;
            fb_blend_rect(x-inner, y+j, 2*inner+1, 1, color, BLEND_25);
        }
    }
    /* Concentric short layers soften the foot without bleaching the item. */
    for (int j = 0; j < 5; j++) {
        int radius = 12 - 2*j, length = 8 + j*glow/4;
        fb_blend_rect(x-radius, y-length, 2*radius+1, length, color, BLEND_12);
    }
    fb_blend_rect(x-3, y-h/2, 7, h/2, color, BLEND_12);
    fb_blend_rect(x-2, y-h*2/3, 5, h*2/3, color, BLEND_12);
    fb_blend_rect(x-1, y-h*4/5, 3, h*4/5, color, BLEND_12);
    fb_blend_rect(x-1, y-h/2, 3, h/2, color, BLEND_25);
    fb_blend_rect(x, y-h, 1, h, color, BLEND_12);
    fb_blend_rect(x, y-h*7/8, 1, h*7/8, color, BLEND_25);
    fb_blend_rect(x, y-h*2/3, 1, h*2/3, color, BLEND_50);
    fb_blend_rect(x, y-h/3, 1, h/3, color, BLEND_ADD);
    fb_blend_rect(x-1, y-glow, 3, glow, color, BLEND_50);
    fb_blend_rect(x, y-glow, 1, glow, COL(R_GRAY, 15), BLEND_50);
    for (int j = -4; j <= 4; j++) {
        int r = 9 - 2*abs(j);
        fb_blend_rect(x-r, y+j, 2*r+1, 1, color, BLEND_25);
        if (abs(j) <= 2)
            fb_blend_rect(x-r/2, y+j, r, 1, color, BLEND_50);
    }
    fb_blend_rect(x, y-8, 1, 9, color, BLEND_ADD);
    fb_blend_rect(x-2, y, 5, 1, COL(R_GRAY, 15), BLEND_50);
    for (unsigned j = 0; j < 8; j++) {
        int age = (phase + j*23u) % 69u;
        int offset = 3 + (int)((j*11u + id) % 13u) + age/12;
        int px = x + (j & 1 ? -offset : offset);
        int py = y - age*(44 + (int)(j%3)*16)/69;
        fb_blend_rect(px, py, 1, 2, color, age < 43 ? BLEND_ADD : BLEND_25);
        if (age < 29)
            fb_blend_rect(px, py+1, 1, 1, COL(R_GRAY, 15), BLEND_50);
    }
}
