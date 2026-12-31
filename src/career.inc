/* One read-only preview. Never load a save into a live player to inspect it. */
static Player *s_preview_stats;
static int s_preview_diff, s_kill_page, s_detail[STATS_TABS], s_photo_margin;
enum { HC_ROWS = 9 };
enum { PHOTO_W = MEM_PHOTO_W, PHOTO_H = MEM_PHOTO_H };
static uint8_t *s_death_photo;
static int s_photo_checked;
static int s_inspect_slot=-1, s_item_page, s_item_pages;
enum { GEAR_TOP=120, GEAR_STEP=40 };

/* Only the scene portion of current and legacy memorials, with the menu palette.
   Keep the preview in memory only while inspecting this character. */
static void load_death_photo(const Player *p)
{
    if (s_photo_checked || !p->fatal_time || !p->photo_id) return;
    s_photo_checked = 1;
    char path[200];
    memorial_path(p, path, sizeof path);
    SDL_Surface *card = SDL_LoadBMP(path);
    if (!card) return;
    int legacy = card->w == 800 && card->h >= 1200;
    if ((legacy || (card->w == MEM_W && card->h >= MEM_LIST_Y)) &&
        card->h <= 4096 && card->format->BytesPerPixel == 1 &&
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
        /* Ignore only paired black padding outside the saved scene. */
        s_photo_margin=0;
        for (int dx=0;dx<PHOTO_W/2-1;dx++) {
            int empty=1;
            for (int y=0;y<PHOTO_H;y++) {
                int sy=legacy?88+y*4/3:MEM_PHOTO_Y+y;
                const uint8_t *row=(uint8_t *)card->pixels+sy*card->pitch+MEM_PHOTO_X;
                int right=PHOTO_W-1-dx;
                if (row[legacy?dx*4/3:dx] || row[legacy?right*4/3:right]) { empty=0; break; }
            }
            if (!empty) break;
            s_photo_margin++;
        }
        if (s_photo_margin>(PHOTO_W-PHOTO_H)/2) s_photo_margin=0;
        s_death_photo = malloc(PHOTO_W * PHOTO_H);
        if (s_death_photo)
            for (int y = 0; y < PHOTO_H; y++) {
                int sy = legacy ? 88 + y * 4 / 3 : MEM_PHOTO_Y + y;
                const uint8_t *row = (uint8_t *)card->pixels + sy * card->pitch + MEM_PHOTO_X;
                for (int x = 0; x < PHOTO_W; x++)
                    s_death_photo[y * PHOTO_W + x] = lut[row[legacy ? x * 4 / 3 : x]];
            }
    }
    SDL_FreeSurface(card);
}

void game_stats_close(void)
{
    s_inspect_slot=-1;
    s_item_page=0;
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
    memset(s_detail,0,sizeof s_detail);
    s_kill_page = 0;
    s_preview_stats = p;
    return 1;
}

/* Render the same town pose and class-specific ground as character selection.
   The card is our scratch buffer until the title and statistics are drawn. */
static int profile_portrait(void *context,uint8_t *pixels)
{
    const Player *p=context;
    CharLook look;
    char weapon[4];
    CharAnim anim;
    const uint8_t *tints[COMP_COUNT]={0};
    build_look(p,&look,weapon,sizeof weapon);
    player_equipment_tints(p,tints);
    enum { W=256,H=140 };
    int x=MEM_PHOTO_X, y=MEM_PHOTO_Y, cx=x+W/2, feet=y+H-29;
    menu_profile_ground(p->cls,cx,feet,pixels);
    if (!charanim_load(&anim,&look,"tn",weapon) || !charanim_load(&anim,&look,"tn","hth")) {
        charanim_draw_layers_tinted(&anim,0,0,cx+(p->cls==3?6:0),feet+(p->cls==3?3:0),tints);
        charanim_free(&anim);
    } else return 0;
    /* Expand backwards in place, keeping a two-pixel grid. */
    int dx=x+(MEM_PHOTO_W-2*W)/2, dy=y+(MEM_PHOTO_H-2*H)/2;
    for (int j=H-1;j>=0;j--)
        for (int i=W-1;i>=0;i--) {
            uint8_t c=pixels[(y+j)*MEM_W+x+i];
            uint8_t *dest=pixels+(dy+j*2)*MEM_W+dx+i*2;
            dest[0]=dest[1]=dest[MEM_W]=dest[MEM_W+1]=c;
        }
    for (int j=y;j<y+H;j++) memset(pixels+j*MEM_W+x,0,j<dy?W:dx-x);
    return 1;
}

int game_stats_export(void)
{
    Player *p=s_preview_stats;
    if (!p || compat_mkdir("screenshots") || compat_mkdir("screenshots/profiles")) return 0;
    char path[224];
    int fallen=p->fallen && p->hardcore;
    snprintf(path,sizeof path,"screenshots/profiles/%s-slot%d-L%d-%lld-%llu.png",
             fallen?"memorial":"profile",p->slot,p->level_num,(long long)time(NULL),
             (unsigned long long)SDL_GetPerformanceCounter());
    if (fallen) {
        char bmp[200];
        memorial_path(p,bmp,sizeof bmp);
        return !video_export_memorial(bmp,path);
    }
    int diff=s_diff, penalty=s_dl_resist, floor=s_dl_res_floor;
    s_diff=s_preview_diff;
    s_dl_resist=units_preview_difficulty(s_diff,"ResistPenalty",0);
    s_dl_res_floor=units_preview_difficulty(s_diff,"ResistFloor",-100);
    int ok=!video_memorial(path,memorial_height(p),profile_portrait,draw_memorial,p);
    s_diff=diff;
    s_dl_resist=penalty;
    s_dl_res_floor=floor;
    return ok;
}

static int stats_pages(const Player *p,int page)
{
    int hc=p->hardcore && p->fallen;
    if (hc && page==0) return s_photo_checked && !s_death_photo ? 1 : 2;
    if (hc && page==1) return 2;
    if (page!=(hc?2:STATS_LIFETIME)) return 1;
    int count=career_boss_list(p,NULL,NULL);
    return (!hc)+(count?(count+2*HC_ROWS-1)/(2*HC_ROWS):1);
}

void game_stats_scroll(int page,int direction)
{
    if (!s_preview_stats || (unsigned)page>=STATS_TABS) return;
    int pages=stats_pages(s_preview_stats,page);
    s_detail[page]=(s_detail[page]+pages+direction)%pages;
}

static void memorial_photo(const Player *p,int w)
{
    int sw=PHOTO_W-2*s_photo_margin, ph=348, pw=sw*ph/PHOTO_H;
    if (pw>w) { pw=w; ph=PHOTO_H*pw/sw; }
    int x=(SCREEN_W-pw)/2, y=111+(348-ph)/2;
    draw_frame(x-1,y-1,pw+2,ph+2,COL(R_GOLD,9));
    for (int j=0;j<ph;j++) {
        const uint8_t *src=s_death_photo+(j*PHOTO_H/ph)*PHOTO_W+s_photo_margin;
        for (int k=0;k<pw;k++) g_fb.px[(y+j)*SCREEN_W+x+k]=src[k*sw/pw];
    }
    char line[256],date[64];
    fatal_date(p,date,sizeof date);
    snprintf(line,sizeof line,"%s   /   %s",p->history[0].area,date);
    text_in(40,461,w,24,line,2,COL(R_GOLD,15));
    fatal_caption(p,line,sizeof line);
    text_in(40,486,w,25,line,2,COL(R_GRAY,15));
}

static void lifetime_overview(const Player *p,int w,int hc)
{
    uint8_t gold=COL(R_GOLD,15),white=COL(R_GRAY,15);
    char line[256];
    if (hc) {
        snprintf(line,sizeof line,"%s: %u",tr("Life lost in last 5 seconds"),p->final_loss);
        if (!s_death_photo) {
            char date[64], cause[256];
            fatal_date(p,date,sizeof date);
            fatal_caption(p,cause,sizeof cause);
            snprintf(line,sizeof line,"%s / %s / %.120s",p->history[0].area,date,cause);
        }
        text_in(40,110,w,28,line,2,gold);
    } else career_metric(p,8,40+w/4,110,w/2,28);
    const int fields[]={0,1,2,3,4,5,9,6,10,11,12,16,13,14,15,7};
    for (int i=0;i<16;i++) {
        int row=i/2, x=40+i%2*(w/2), y=145+row*35;
        if (!(row%2)) fb_fill_rect(x,y,w/2-2,33,COL(R_GOLD,1));
        career_metric(p,fields[i],x+5,y,w/2-12,33);
    }
    fb_hline(40,39+w,426,COL(R_GOLD,8));
    for (int i=0;i<2;i++) {
        int amount=i?p->peak_survived:p->peak_attack;
        if (!amount) continue;
        int x=40+i*w/2;
        text_in(x,430,w/2,24,tr(i?"Biggest hit survived":"Biggest hit dealt"),2,gold);
        snprintf(line,sizeof line,"%d   /   %s",amount,i?p->peak_source:p->peak_enemy);
        text_in(x,455,w/2,24,line,2,white);
    }
    draw_assists(p,40,482,w);
}

static void memorial_enemies(const Player *p,int w)
{
    unsigned acts[ACT_KEYS]={0};
    int rows[sizeof p->named/sizeof p->named[0]];
    int n=career_boss_list(p,acts,rows);
    unsigned long long sum=0;
    for (int i=0;i<n;i++) sum+=p->named[rows[i]].kills;
    int cols=1+(p->champion_kills!=0)+(n!=0);
    for(int i=0;i<ACT_KEYS;i++) cols+=acts[i]!=0;
    char buf[128];
    uint8_t gold=COL(R_GOLD,15),white=COL(R_GRAY,15);
    for(int i=-2,c=0;i<=ACT_KEYS;i++) {
        unsigned long long kills=i==-2?p->kills:i==-1?p->champion_kills:i==ACT_KEYS?sum:acts[i];
        if(!kills && i!=-2) continue;
        int x=40+c++*w/cols;
        text_in(x,120,w/cols,26,i==-2?tr("Monsters killed"):i==-1?tr("Champions"):i==ACT_KEYS?tr("Named elites"):career_boss_name(act_keys[i]),2,gold);
        snprintf(buf,sizeof buf,"%llu",kills);
        text_in(x,148,w/cols,27,buf,2,white);
    }
    fb_hline(40,39+w,181,COL(R_GOLD,8));
    int start=s_kill_page*2*HC_ROWS, lines=(n-start+1)/2;
    if(lines>HC_ROWS) lines=HC_ROWS;
    for(int i=0;i<2*HC_ROWS && start+i<n;i++) {
        int idx=rows[start+i], row=i%lines, x=40+i/lines*(w/2), y=191+34*row;
        if(!(row%2)) fb_fill_rect(x,y,w/2-4,32,COL(R_GOLD,1));
        snprintf(buf,sizeof buf,"%u",p->named[idx].kills);
        int digits=font_width(buf,2)+14;
        draw_text_fit(x+7,y+7,w/2-digits-16,career_boss_name(p->named[idx].key),2,white);
        text_in(x+w/2-6-digits,y,digits,32,buf,2,gold);
    }

}

/* Inspect only the equipment reconstructed from the selected save. */
static int gear_slot(const Player *p,int start,int direction)
{
    for (int i=0;i<SLOT_COUNT;i++) {
        start=(start+direction+SLOT_COUNT)%SLOT_COUNT;
        if (p->equip[start].type) return start;
    }
    return -1;
}

static int gear_visible(const Player *p,int tab)
{
    return p->hardcore && p->fallen ? tab==1 && s_detail[tab]==1 : tab==STATS_CHARACTER;
}

static int gear_list_width(void) { return (SCREEN_W-80)*2/5; }

int game_stats_item_input(int tab,const InputState *in,const InputState *raw,int back)
{
    const Player *p=s_preview_stats;
    if (!p || !gear_visible(p,tab)) return 0;
    int x=raw->mouse_x-40, y=raw->mouse_y, w=SCREEN_W-80;
    int click=raw->mouse_pressed && x>=0 && x<w;
    int slot=-1;
    if (s_inspect_slot<0) {
        if (back) return 0;
        int hc=p->fallen && p->hardcore, top=hc?182:334, step=hc?66:39;
        if (in->confirm || (click && y>=536 && y<564 && x>=w/3 && x<w*2/3))
            slot=gear_slot(p,-1,1);
        else if (click && y>=top && y<top+5*step) {
            slot=2*((y-top)/step)+(x>=w/2);
            if (!p->equip[slot].type) return 1;
        }
    } else {
        if (back || raw->mouse_right_pressed || in->menu_left || in->menu_right) {
            s_inspect_slot=-1;
            return back || raw->mouse_right_pressed;
        }
        if (in->menu_up || in->menu_down || raw->mouse_wheel)
            slot=gear_slot(p,s_inspect_slot,in->menu_up || raw->mouse_wheel>0?-1:1);
        else if (click && x<gear_list_width() && y>=GEAR_TOP && y<GEAR_TOP+GEAR_STEP*SLOT_COUNT) {
            int row=(y-GEAR_TOP)/GEAR_STEP;
            for (int i=0;i<SLOT_COUNT;i++)
                if (p->equip[i].type && row--==0) { slot=i; break; }
            if (slot<0) return 1;
        } else {
            if (click && y>=536 && y<564 && x<w/3) s_inspect_slot=-1;
            else if ((in->confirm || click) && s_item_pages>1)
                s_item_page=(s_item_page+1)%s_item_pages;
            return in->confirm || raw->mouse_pressed;
        }
    }
    if (slot<0) return 0;
    s_inspect_slot=slot;
    s_item_page=0;
    s_item_pages=1;
    return 1;
}

static void inspect_equipment(const Player *p,int w)
{
    uint8_t gold=COL(R_GOLD,15),white=COL(R_GRAY,15),bronze=COL(R_GOLD,8);
    int left=gear_list_width(), x=40+left+14, width=w-left-14;
    char label[160];
    for (int i=0,row=0;i<SLOT_COUNT;i++) {
        const Item *it=&p->equip[i];
        if (!it->type) continue;
        int y=GEAR_TOP+row++*GEAR_STEP;
        if (i==s_inspect_slot) {
            fb_fill_rect(40,y,left,39,COL(R_GOLD,2));
            draw_frame(40,y,left,39,gold);
        } else if (row%2) fb_fill_rect(40,y,left,39,COL(R_GOLD,1));
        items_draw_gear_icon(it,44,y+2,35);
        uint8_t color=items_label_color(it);
        if (it->quality==QUALITY_NORMAL && (it->sockets || it->ethereal)) color=COL(R_GRAY,12);
        text_in(82,y,left-49,39,items_label(it,label,sizeof label),2,color);
    }
    draw_frame(x,GEAR_TOP,width,399,bronze);
    const Item *it=&p->equip[s_inspect_slot];
    items_draw_gear_icon(it,x+(width-108)/2,GEAR_TOP+5,108);
    fb_hline(x+18,x+width-19,GEAR_TOP+118,bronze);
    TipLine lines[TIP_MAX],wrapped[TIP_MAX*3];
    int count=item_tip(p,it,lines);
    if (!count) return;
    if (it->quality==QUALITY_NORMAL && (it->sockets || it->ethereal)) lines[0].color=COL(R_GRAY,12);
    /* Measurement subtracts one step. Keep a readable two-step font and
       page long descriptions instead of shrinking the entire tooltip. */
    for (int i=0;i<count;i++) lines[i].scale=3;
    int n=layout_tip(lines,count,wrapped,width-26,-1);
    int step=font_height(2)+3, rows=260/step;
    if (rows<1) rows=1;
    s_item_pages=n?(n+rows-1)/rows:1;
    if (s_item_page>=s_item_pages) s_item_page=0;
    int start=s_item_page*rows;
    for (int i=0;i<rows && start+i<n;i++) {
        TipLine *line=&wrapped[start+i];
        font_draw_output(x+width/2,GEAR_TOP+128+i*step,line->text,2,line->color,1);
    }
    if (s_item_pages>1) {
        snprintf(label,sizeof label,tr("%d de %d"),s_item_page+1,s_item_pages);
        text_in(x,GEAR_TOP+8,width/3,23,label,2,gold);
    }
    text_in(40,536,w/3,28,tr("Up/Down: Item   B: Back"),2,white);
    text_in(40+w/3,536,w/3,28,tr(s_item_pages>1?"A: Next page":p->fallen?"Final equipment":"Equipment"),2,gold);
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
    char titled[128];
    player_display_name(p,titled,sizeof titled);
    snprintf(line, sizeof line, "%s   /   %s   /   %s %d   /   %s", titled, game_class_name(p->cls),
             str_get("strchrlvl"), p->level_num, tr(k_diff_names[s_preview_diff]));
    text_in(40, 28, w, 34, line, 2, gold);
    const char *titles[] = {tr("Personaje"), tr("Lifetime statistics"), tr("Death history")};
    int memorial=p->hardcore && p->fallen;
    if (memorial) {
        titles[0]=tr("Hardcore Memorial");
        titles[1]=tr("Personaje");
        titles[2]=tr("Monsters killed");
    }
    for (int i = 0; i < STATS_TABS; i++) {
        int x = 40 + i * w / STATS_TABS;
        text_in(x, 71, w / STATS_TABS, 29, titles[i], 2, i == page ? gold : white);
        if (i == page) fb_hline(x + 4, x + w / STATS_TABS - 4, 102, gold);
    }
    if (s_inspect_slot>=0 && gear_visible(p,page)) {
        inspect_equipment(p,w);
        text_in(40+w*2/3,536,w/3,28,tr("Y: Export PNG"),2,gold);
        return;
    }
    int detail=s_detail[page];
    if (memorial && page==0) {
        load_death_photo(p);
        if (!detail && s_death_photo) memorial_photo(p,w);
        else lifetime_overview(p,w,1);
    } else if ((memorial && page==2) || (!memorial && page==STATS_LIFETIME && detail)) {
        s_kill_page=detail-(!memorial);
        memorial_enemies(p,w);
    } else if (memorial && detail) {
        text_in(40,122,w,38,tr("Final equipment"),3,gold);
        career_gear(p,40,182,w,66,1);
    }
    else if (page == STATS_CHARACTER || memorial) {
        int old_penalty = s_dl_resist, old_floor = s_dl_res_floor;
        s_dl_resist = units_preview_difficulty(s_preview_diff, "ResistPenalty", 0);
        s_dl_res_floor = units_preview_difficulty(s_preview_diff, "ResistFloor", -100);
        career_attributes(p, 40, memorial?124:112, w, memorial?52:0);
        s_dl_resist = old_penalty;
        s_dl_res_floor = old_floor;
        if (!memorial) {
            fb_hline(40,39+w,324,COL(R_GOLD,8));
            career_gear(p,40,334,w,39,0);
        }
    } else if (page==STATS_LIFETIME) {
        lifetime_overview(p,w,0);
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
    int pages=stats_pages(p,page);
    if (pages>1) {
        char number[64];
        snprintf(number,sizeof number,tr("%d de %d"),detail+1,pages);
        snprintf(line,sizeof line,tr("Up / Down: %s"),number);
        text_in(40,511,w,24,line,2,gold);
    }
    if (gear_visible(p,page) && gear_slot(p,-1,1)>=0) {
        text_in(40,536,w/3,28,tr("Left / Right: Tabs     B: Back"),2,white);
        text_in(40+w/3,536,w/3,28,tr("A: Inspect gear"),2,gold);
    } else text_in(40,536,w*2/3,28,tr("Left / Right: Tabs     B: Back"),2,white);
    text_in(40+w*2/3,536,w/3,28,tr("Y: Export PNG"),2,gold);
}
