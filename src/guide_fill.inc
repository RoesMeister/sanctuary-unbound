/* The guide is a local pause screen. Only look in the unlocked stash pages
   in town, and never write inventory state from a network or guest UI. */
enum { GUIDE_CUBE = -2, GUIDE_BAG = -1, GUIDE_MAX = CUBE_W * CUBE_H };
typedef struct { int tab, index; unsigned mask; } GuideSource;
typedef struct {
    int count, need[GUIDE_MAX], have[7];
    GuideSource src[GUIDE_MAX];
} GuidePlan;

static int guide_solo(const Player *p)
{
    return !s_demo && !s_net_local && !s_frame && s_num_local == 1 && s_num_players == 1 &&
           p == &s_pl[s_local[0]] && p->level && !p->net_departed;
}

static int guide_town(const Player *p)
{
    return guide_solo(p) && p->level->town;
}

static const Item *guide_item(const Player *p, GuideSource src)
{
    return src.tab == GUIDE_CUBE ? &p->cube[src.index] : src.tab == GUIDE_BAG ?
           &p->bag[src.index] : &stash_items_const(p, src.tab)[src.index];
}

/* Match each physical ingredient once, even when two rules overlap. */
static int guide_assign(GuidePlan *plan, GuideSource candidate, unsigned *seen)
{
    for (int pass = 0; pass <= 1; pass++)
        for (int i = 0; i < plan->count; i++) {
            if (!(candidate.mask & (1u << plan->need[i])) || (*seen & (1u << i))) continue;
            GuideSource old = plan->src[i];
            if (!!old.mask != pass) continue;
            *seen |= 1u << i;
            if (!old.mask || guide_assign(plan, old, seen)) {
                plan->src[i] = candidate;
                return 1;
            }
        }
    return 0;
}

static int guide_plan(const Player *p, int recipe, const CubeLine *lines, int n, GuidePlan *plan)
{
    *plan = (GuidePlan){0};
    if (n <= 0 || n > 7) return 0;
    for (int k = 0; k < n; k++) {
        if (lines[k].qty < 1 || lines[k].qty > GUIDE_MAX - plan->count) return 0;
        for (int i = 0; i < lines[k].qty; i++) plan->need[plan->count++] = k;
    }
    int matched = 0;
    int end = guide_town(p) ? STASH_LABELS : 0;
    for (int tab = recipe < 0 ? GUIDE_BAG : GUIDE_CUBE; tab < end && matched < plan->count; tab++) {
        if (tab >= 0 && !stash_tab_available(p, tab)) continue;
        int count = tab == GUIDE_CUBE ? p->cube_count : tab == GUIDE_BAG ? p->bag_count : stash_count(p, tab);
        for (int j = 0; j < count && matched < plan->count; j++) {
            GuideSource src = {tab, j, 0};
            const Item *it = guide_item(p, src);
            if (!it->type || !strcmp(it->type->code, "box")) continue;
            for (int k = 0; k < n; k++)
                if (recipe >= 0 ? cube_matches_input(recipe, k, it) : it->type == lines[k].icon)
                    src.mask |= 1u << k;
            if (!src.mask) continue;
            int units = is_potion(it->type) || !strcmp(it->type->code, "key") ||
                         (items_scroll_kind(it->type) && !items_is_tome(it->type)) ? stack_count(it) : 1;
            for (int u = 0; u < units && matched < plan->count; u++) {
                unsigned seen = 0;
                if (!guide_assign(plan, src, &seen)) break;
                matched++;
            }
        }
    }
    for (int i = 0; i < plan->count; i++)
        if (plan->src[i].mask) plan->have[plan->need[i]]++;
    return matched == plan->count;
}

static int guide_selected(const Player *p, GuidePlan *plan)
{
    int cat = s_pause->guide_cat, sel = s_pause->guide_sel;
    CubeLine lines[7] = {0}, out;
    if (cat == CUBE_CAT_RUNEWORDS) {
        const ItemType *runes[6];
        int w = guide_runeword(sel);
        if (w < 0) return 0;
        int n = items_runeword_runes(w, runes);
        for (int k = 0; k < n; k++) {
            lines[k].icon = runes[k];
            lines[k].qty = 1;
        }
        return guide_plan(p, -1, lines, n, plan);
    }
    int recipe = guide_recipe(cat, sel);
    if (recipe < 0) return 0;
    int n = cube_recipe_info(recipe, lines, 7, &out);
    return guide_plan(p, recipe, lines, n, plan);
}

static int guide_store(Player *p, const Item *it)
{
    if (!guide_town(p)) return bag_add(p, it);
    for (int t = 0; t < stash_tabs(p); t++)
        if (stash_add(p, t, it)) return 1;
    if (bag_add(p, it)) return 1;
    if (!is_quest_item(it->type))
        for (int t = STASH_SHARED0; t < STASH_LABELS; t++)
            if (stash_tab_available(p, t) && stash_add(p, t, it)) return 1;
    return 0;
}

/* Place larger pieces first. Memoize failed occupancy masks so an impossible
   layout is bounded by the 4096 possible patterns of the 3x4 Cube. */
static int guide_pack(Player *p, const Item *items, const int *order, int n, unsigned mask, uint8_t *failed)
{
    if (!n) return 1;
    if (failed[mask]) return 0;
    const Item *item = &items[*order];
    int w = item->type->inv_w, h = item->type->inv_h;
    if (w < 1 || h < 1 || w > CUBE_W || h > CUBE_H) return 0;
    for (int y = 0; y <= CUBE_H - h; y++)
        for (int x = 0; x <= CUBE_W - w; x++) {
            unsigned cells = 0;
            for (int b = 0; b < h; b++)
                cells |= ((1u << w) - 1) << ((y + b) * CUBE_W + x);
            if ((mask & cells) || !cube_add_at(p, item, x, y)) continue;
            if (guide_pack(p, items, order + 1, n - 1, mask | cells, failed)) return 1;
            p->cube_count--;
        }
    failed[mask] = 1;
    return 0;
}

static int guide_move(Player *p, const GuidePlan *plan)
{
    Item items[GUIDE_MAX];
    int order[GUIDE_MAX];
    /* Remove from high indices first to keep all lower references valid. */
    int end = guide_town(p) ? STASH_LABELS : 0;
    for (int k = 0; k < plan->count; k++)
        if (plan->src[k].tab >= end) return 0;
    for (int tab = GUIDE_CUBE; tab < end; tab++) {
        if (tab >= 0 && !stash_tab_available(p, tab)) continue;
        int count = tab == GUIDE_CUBE ? p->cube_count : tab == GUIDE_BAG ? p->bag_count : stash_count(p, tab);
        for (int i = count - 1; i >= 0; i--)
            for (int k = 0; k < plan->count; k++) {
                if (plan->src[k].tab != tab || plan->src[k].index != i) continue;
                Item *it = tab == GUIDE_CUBE ? &p->cube[i] : tab == GUIDE_BAG ? &p->bag[i] : &stash_items(p, tab)[i];
                if (is_potion(it->type)) {
                    items[k] = potion_take_one(it);
                    if (it->amount > 0) continue;
                } else {
                    items[k] = *it;
                    if (it->amount > 1 && (!strcmp(it->type->code, "key") ||
                        (items_scroll_kind(it->type) && !items_is_tome(it->type)))) {
                        items[k].amount = 1;
                        it->amount--;
                        continue;
                    }
                }
                if (tab == GUIDE_CUBE) cube_remove(p, i);
                else if (tab == GUIDE_BAG) bag_remove(p, i);
                else stash_remove(p, tab, i);
            }
    }
    while (p->cube_count) {
        if (!guide_store(p, &p->cube[p->cube_count - 1])) return 0;
        p->cube_count--;
    }
    for (int i = 0; i < plan->count; i++) {
        int j = i;
        const ItemType *t = items[i].type;
        while (j > 0) {
            const ItemType *prev = items[order[j-1]].type;
            if (prev->inv_w * prev->inv_h >= t->inv_w * t->inv_h) break;
            order[j] = order[j-1];
            j--;
        }
        order[j] = i;
    }
    uint8_t failed[1 << GUIDE_MAX] = {0};
    return guide_pack(p, items, order, plan->count, 0, failed);
}

static const char *guide_check(const Player *p, GuidePlan *plan)
{
    if (!guide_solo(p) || (s_pause->guide_runes && !guide_town(p))) return "Town only";
    if (!s_pause->guide_runes && bag_index_of(p, "box") < 0) return "Keep the Cube in your inventory";
    if (p->held.type) return "Put the held item away first";
    if (!guide_selected(p, plan)) return "Missing ingredients";
    return NULL;
}

static int guide_fetch_runes(Player *p, const GuidePlan *plan)
{
    /* Slots already in the backpack stay put. Never touch the Cube or socket anything. */
    for (int t = 0; t < STASH_LABELS; ++t) {
        if (!stash_tab_available(p, t)) continue;
        for (int j = stash_count(p,t) - 1; j >= 0; --j)
            for (int k = 0; k < plan->count; ++k)
                if (plan->src[k].tab == t && plan->src[k].index == j) {
                    if (!bag_add(p, &stash_items(p,t)[j])) return 0;
                    stash_remove(p,t,j);
                    break;
                }
    }
    return 1;
}

static int guide_has_base(const Player *p, int w)
{
    for (int t = GUIDE_BAG; t < STASH_LABELS; ++t) {
        if (t >= 0 && (!guide_town(p) || !stash_tab_available(p,t))) continue;
        const Item *items = t < 0 ? p->bag : stash_items_const(p,t);
        int n = t < 0 ? p->bag_count : stash_count(p,t);
        for (int i = 0; i < n; ++i)
            if (items_runeword_base(w, &items[i])) return 1;
    }
    return 0;
}

static const char *guide_fill(Player *p)
{
    GuidePlan plan;
    const char *error = guide_check(p, &plan);
    if (error) return error;
    Player *backup = malloc(sizeof *backup);
    SharedStashPage *before = malloc(sizeof s_shared_pages);
    if (!backup || !before) {
        free(backup);
        free(before);
        return "Transfer failed";
    }
    *backup = *p;
    memcpy(before, s_shared_pages, sizeof s_shared_pages);
    if (!(s_pause->guide_runes ? guide_fetch_runes(p, &plan) : guide_move(p, &plan))) error = "Not enough space";
    else {
        int shared = memcmp(before, s_shared_pages, sizeof s_shared_pages) != 0;
        int saved = shared ? shared_stash_flush() && shared_stash_commit(p) :
                    (!s_save_dir[0] || write_checkpoint(p, 0));
        if (!saved) error = "Transfer failed";
    }
    if (error) {
        memcpy(s_shared_pages, before, sizeof s_shared_pages);
        *p = *backup;
    } else {
        refresh_look(p);
    }
    free(before);
    free(backup);
    return error;
}

/* Stock stays unchanged during the solo pause until a transfer succeeds. */
static int guide_stock(int recipe, const CubeLine *lines, int n, int *have, int row, int key)
{
    if (!s_pause->guide_cached[row] || s_pause->guide_key[row] != key) {
        GuidePlan plan;
        const Player *p = &s_pl[s_local[0]];
        s_pause->guide_complete[row] = guide_plan(p, recipe, lines, n, &plan) &&
                                       (recipe >= 0 || guide_has_base(p, key));
        memcpy(s_pause->guide_have[row], plan.have, sizeof plan.have);
        s_pause->guide_key[row] = key;
        s_pause->guide_cached[row] = 1;
    }
    memcpy(have, s_pause->guide_have[row], n * sizeof *have);
    return s_pause->guide_complete[row];
}
