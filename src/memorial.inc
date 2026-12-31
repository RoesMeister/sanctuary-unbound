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

static void career_gear(const Player *p, int left, int top, int width, int step, int memorial)
{
    char line[256];
    for (int i = 0; i < SLOT_COUNT; i++) {
        const Item *item = &p->equip[i];
        int x = left + (i % 2) * (width / 2), y = top + (i / 2) * step;
        if (item->type) {
            items_draw_gear_icon(item, x, y, 36);
            items_label(item, line, sizeof line);
            uint8_t color=items_label_color(item);
            if (memorial && item->quality==QUALITY_NORMAL && (item->sockets || item->ethereal))
                color=COL(R_GRAY,12);
            text_in(x+40,y,width/2-46,36,line,2,color);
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

static const char *const act_keys[] = {"Andariel","Duriel","Mephisto","Diablo","Baal Crab"};
enum { ACT_KEYS = sizeof act_keys / sizeof act_keys[0] };

/* Keep act bosses visible when paging through the remaining named enemies. */
static int career_boss_list(const Player *p, unsigned *acts, int *rows)
{
    int count = 0;
    for (unsigned i=0;i<p->named_count;i++) {
        if (!p->named[i].kills) continue;
        int a=0;
        while (a<ACT_KEYS && strcmp(act_keys[a],p->named[i].key)) a++;
        if (a<ACT_KEYS) {
            if (acts) acts[a]=p->named[i].kills;
        } else {
            if (rows) rows[count]=i;
            count++;
        }
    }
    return count;
}

static const char *career_boss_name(const char *key)
{
    if (!strcmp(key,"@clone")) return tr("Diablo Clone");
    if (!strcmp(key,"uberdiablo")) return tr("Uber Diablo");
    if (!strcmp(key,"uberbaal")) return tr("Uber Baal");
    if (!strcmp(key,"ubermephisto")) return tr("Uber Mephisto");
    if (!strcmp(key,"uberizual")) return tr("Uber Izual");
    if (!strcmp(key,"uberduriel")) return tr("Uber Duriel");
    return str_get(key);
}

/* The five act bosses stay in story order. Extra rows only for recorded names. */
static int memorial_height(const Player *p)
{
    int n = career_boss_list(p,NULL,NULL);
    return MEM_LIST_Y + 50 + (n<=24 ? 28*((n+1)/2) : 19*((n+2)/3)) + 25;
}

static void career_metric(const Player *p, int i, int x, int y, int w, int h)
{
    const char *names[] = {"Time played","Distance traveled","Monsters killed","Oro",
                            "Life lost","Mana spent","Pociones","Ears collected","Deaths",
                            "Closest call","Damage dealt","Critical hits","Uniques found",
                            "Runes found","Highest rune","Players killed","Mercenary deaths"};
    unsigned long long values[] = {0,0,p->kills,p->gold_found,p->life_lost,p->mana_spent,
                                   p->potions_used,p->ears_collected,p->deaths,
                                   p->closest_call,p->damage_dealt,p->critical_hits,p->uniques_found,
                                   p->runes_found,p->highest_rune,p->player_kills,p->merc_deaths};
    char buf[64];
    unsigned sec=p->played_ticks/TICK_RATE;
    if (!i) snprintf(buf,sizeof buf,"%u:%02u:%02u",sec/3600,sec/60%60,sec%60);
    else if (i==1 && p->distance_mm<1000000) snprintf(buf,sizeof buf,"%llu m",p->distance_mm/1000);
    else if (i==1) snprintf(buf,sizeof buf,"%llu.%02llu km",p->distance_mm/1000000,p->distance_mm/10000%100);
    else if (i==14) {
        char code[16]; snprintf(code,sizeof code,"r%02u",p->highest_rune);
        const ItemType *r=p->highest_rune?items_find(code):NULL;
        snprintf(buf,sizeof buf,"%s",r && r->name?r->name:"-");
    } else if (i==9 && !values[i]) strcpy(buf,"-");
    else snprintf(buf,sizeof buf,"%llu",values[i]);
    int scale=font_fit(buf,2,w/2), digits=font_width(buf,scale)+4;
    int left=w-digits-22;
    const char *label=tr(names[i]);
    int size=font_fit(label,2,left);
    draw_text_fit(x+7,y+(h-font_height(size))/2,left,label,size,COL(R_GOLD,15));
    text_in(x+w-digits-7,y,digits,h,buf,scale,COL(R_GRAY,15));
}

static void draw_memorial(void *context, int top, int height)
{
    const Player *p = context;
    uint8_t gold=COL(R_GOLD,15), white=COL(R_GRAY,15), bronze=COL(R_GOLD,7);
    char line[256];
    draw_frame(8,8-top,MEM_W-16,height-16,gold);
    draw_frame(12,12-top,MEM_W-24,height-24,bronze);
    unsigned acts[ACT_KEYS]={0};
    int rows[sizeof p->named/sizeof p->named[0]];
    int n=career_boss_list(p,acts,rows);
    int cols=n<=24?2:3, step=n<=24?28:19, lines=(n+cols-1)/cols;
    unsigned long long sum=0;
    for (int i=0;i<n;i++) {
        int k=rows[i], row=i%lines, x=24+(i/lines)*(1152/cols), y=MEM_LIST_Y+50+row*step-top;
        sum+=p->named[k].kills;
        if (y<0 || y>=SCREEN_H) continue;
        int w=1152/cols-10;
        if (!(row%2)) fb_fill_rect(x+5,y,w,step-1,COL(R_GOLD,1));
        snprintf(line,sizeof line,"%u",p->named[k].kills);
        int digits=font_width(line,2)+16;
        draw_text_fit(x+13,y+(step-font_height(2))/2,w-digits-10,career_boss_name(p->named[k].key),2,white);
        text_in(x+5+w-digits,y,digits,step,line,2,gold);
    }
    if (top) return;
    int profile=!(p->hardcore && p->fallen);
    text_in(24,18,564,39,tr(profile?"Character Profile":"Hardcore Memorial"),4,gold);
    char titled[128];
    player_display_name(p,titled,sizeof titled);
    snprintf(line,sizeof line,"%s   /   %s   /   %s %d",titled,
             game_class_name(p->cls),str_get("strchrlvl"),p->level_num);
    text_in(612,18,564,39,line,4,gold);
    fb_hline(24,1175,59,bronze);
    draw_frame(MEM_PHOTO_X-1,MEM_PHOTO_Y-1,MEM_PHOTO_W+2,MEM_PHOTO_H+2,bronze);
    if (profile) {
        text_in(610,76,564,38,tr(p->hardcore?"Hardcore":"Softcore"),4,p->hardcore?COL(R_RED,14):gold);
        char act[48];
        snprintf(act,sizeof act,tr("Acto %d"),p->act);
        snprintf(line,sizeof line,"%s   /   %s",act,tr(k_diff_names[s_diff]));
        text_in(610,117,564,25,line,2,white);
        snprintf(line,sizeof line,"%s   %u",tr("Deaths"),p->deaths);
        text_in(610,148,564,25,line,2,gold);
    } else {
        char date[64], act[48];
        fatal_date(p,date,sizeof date);
        snprintf(act,sizeof act,tr("Acto %d"),p->death_act);
        snprintf(line,sizeof line,"%s   /   %s   /   %s",act,p->history[0].area,tr(k_diff_names[p->death_diff]));
        text_in(610,71,564,27,line,2,gold);
        text_in(610,98,564,22,date,2,white);
        fatal_caption(p,line,sizeof line);
        text_in(610,128,564,26,line,2,white);
        snprintf(line,sizeof line,"%s: %u",tr("Life lost in last 5 seconds"),p->final_loss);
        text_in(610,155,564,22,line,2,white);
    }
    fb_hline(626,1159,185,bronze);
    for (int i=0;i<8;i++)
        career_metric(p,i,610+282*(i%2),190+27*(i/2),282,25);
    fb_hline(626,1159,298,bronze);
    for (int i=0;i<2;i++) {
        int x=610+282*i, amount=i?p->peak_survived:p->peak_attack;
        if (!amount) continue;
        text_in(x,301,282,24,tr(i?"Biggest hit survived":"Biggest hit dealt"),2,gold);
        snprintf(line,sizeof line,"%d   /   %s",amount,i?p->peak_source:p->peak_enemy);
        text_in(x,322,282,27,line,2,white);
    }
    fb_hline(24,1175,363,bronze);
    fb_vline(600,375,566,bronze);
    career_attributes(p,24,373,564,p->assists_used ? 24 : 28);
    text_in(612,368,564,23,tr(profile?"Equipment":"Final equipment"),2,gold);
    career_gear(p,614,392,564,36,1);
    fb_hline(24,1175,577,bronze);
    int columns=(p->kills!=0)+(p->champion_kills!=0)+(n!=0);
    for (int i=0;i<ACT_KEYS;i++) columns+=acts[i]!=0;
    for (int i=-2,col=0;i<=ACT_KEYS;i++) {
        unsigned long long total=i==-2?p->kills:i==-1?p->champion_kills:i==ACT_KEYS?sum:acts[i];
        if (!total) continue;
        const char *label=i==-2?tr("Monsters killed"):i==-1?tr("Champions"):i==ACT_KEYS?tr("Named elites"):career_boss_name(act_keys[i]);
        int x=24+col++*1152/columns, w=1152/columns;
        text_in(x,584,w,24,label,2,gold);
        snprintf(line,sizeof line,"%llu",total);
        text_in(x,608,w,26,line,2,white);
    }
    fb_hline(24,1175,641,bronze);
    const int extra[]={9,10,11,16,12,13,14,15};
    for (int i=0;i<8;i++) career_metric(p,extra[i],24+288*(i%4),644+25*(i/4),288,24);
    if (n) fb_hline(24,1175,696,bronze);
    if (p->assists_used) draw_assists(p,24,545,564);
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
            video_memorial(path, memorial_height(p), NULL, draw_memorial, p))
            fprintf(stderr, "Hardcore memorial failed: %s\n", path);
    }
}
