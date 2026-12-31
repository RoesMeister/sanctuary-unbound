/* SDL already converts finger coordinates to the letterboxed logical canvas.
   Keep the touch state local to this client. Never send finger IDs over LAN. */
enum { TC_STICK, TC_USE, TC_BACK, TC_DROP, TC_PAGE, TC_BANK, TC_WEAPON, TC_PAUSE, TC_BAG,
       TC_MAP, TC_RUN, TC_LOOT, TC_PREV, TC_NEXT, TC_HIDE, TC_LIFE, TC_MANA, TC_SWIPE, TC_COUNT };
typedef struct { int x,y,r; const char *label; } TouchKey;
typedef struct { SDL_FingerID id; int held,x,y; } TouchFinger;
static TouchFinger fingers[TC_COUNT];
static int touch_menu=1, touch_hidden, touch_dir;
static Uint32 touch_repeat, touch_scroll_end;
static float touch_scroll;

/* Personal LAN pause is drawn with a temporary s_pause pointer. After rendering
   and while polling events, consult the local touch seat explicitly. */
static const PauseMenu *touch_pause(void)
{
    return !touch_menu && personal_pause_enabled() ? &s_local_pause[0] : &s_main_pause;
}

static int touch_panel(void)
{
    if (touch_menu || touch_pause()->paused || s_num_local != 1) return 1;
    const Player *p=&s_pl[s_local[0]];
    return p->inv_open || p->wp_open || p->dialog_npc>=0 || p->reading || p->chat_open;
}

static void touch_layout(TouchKey *b)
{
    int w=SCREEN_W, h=SCREEN_H, panel=touch_panel();
    int x=w-139, y=h-251;
    if(panel) {
        const PauseMenu *pm=touch_pause();
        int pause=!touch_menu && pm->paused && !pm->guide_open;
        int r=w>=1152?81:64;
        b[TC_STICK]=(TouchKey){r+5,h-125,r,NULL};
        for(int i=0;i<4;i++)
            b[TC_USE+i]=(TouchKey){w-44-((i&1)?72:0),h-95-76*(i/2),34,input_mapping_name(i)};
        if(!pause && !touch_menu){
            b[TC_BAG]=(TouchKey){w-61,34,25,tr("Inventario")};
            b[TC_BANK]=(TouchKey){41,h-260,30,NULL};
            b[TC_WEAPON]=(TouchKey){w-43,h-250,30,NULL};
        }
        if(!pause){
            b[TC_PREV]=(TouchKey){40,108,30,"L1"};
            b[TC_NEXT]=(TouchKey){w-40,108,30,"R1"};
        }
        if(!touch_menu) b[TC_HIDE]=(TouchKey){36,35,23,touch_hidden?"+":"-"};
        if(touch_hidden && !touch_menu) for(int i=0;i<TC_HIDE;i++) b[i].r=0;
    } else {
        /* Keep the middle free for active effects. Align both hit boxes above
           the scaled HUD and leave a gap beside the hide button. */
        int bottom=55*w/hud_width(1)+30;
        if(bottom<98)bottom=98;
        int hide_x=202;
        b[TC_HIDE]=(TouchKey){hide_x,h-bottom,23,touch_hidden?"+":"-"};
        if(touch_hidden) return;
        b[TC_PAUSE]=(TouchKey){hide_x+82,h-bottom,25,tr("Menu")};
        b[TC_BAG]=(TouchKey){w-hide_x-24,h-bottom,25,tr("Inventario")};
        b[TC_STICK]=(TouchKey){121,h-216,82,NULL};
        b[TC_BANK]=(TouchKey){120,h-351,32,NULL};
        b[TC_WEAPON]=(TouchKey){w-139,h-399,31,NULL};
        b[TC_MAP]=(TouchKey){x+76,h-399,30,NULL};
        b[TC_RUN]=(TouchKey){219,h-306,31,NULL};
        b[TC_LOOT]=(TouchKey){246,h-225,31,NULL};
        b[TC_USE]=(TouchKey){x+73,y,37,input_mapping_name(0)};
        b[TC_BACK]=(TouchKey){x,y+73,37,input_mapping_name(1)};
        b[TC_DROP]=(TouchKey){x-73,y,37,input_mapping_name(2)};
        b[TC_PAGE]=(TouchKey){x,y-73,37,input_mapping_name(3)};
        b[TC_LIFE]=(TouchKey){69*w/hud_width(1),h-53*w/hud_width(1),53,NULL};
        b[TC_MANA]=(TouchKey){w-71*w/hud_width(1),h-53*w/hud_width(1),53,NULL};
    }
}

static void touch_cancel(void)
{
    memset(fingers,0,sizeof fingers);
    touch_dir=0;
    touch_scroll=0;
}

/* Never turn a skill icon tap into a purchase. Only the displayed Learn
   button can spend a skill point, and it targets that exact skill. */
static int touch_points(int x,int y,PlayerInput *pi)
{
    if(touch_menu || touch_pause()->paused || s_num_local!=1) return 0;
    const Player *p=&s_pl[s_local[0]];
    if(!direct_panel(p)) return 0;
    if(pi->skill_tree) return 1;
    int px=panel_x(p), width=px-PANEL_W-8;
    if(x>=0 && x<164){
        for(int a=0;a<4;a++) if(abs(y-PANEL_Y-k_attr_y[a]-8)<=25){
            pi->skill_tree=(x>=116 && p->stat_points>0?PANEL_ADD:PANEL_ATTR)+a;
            break;
        }
    } else if(x>=px+227 && y>=PANEL_Y+110 && y<PANEL_Y+431){
        int page=3-(y-PANEL_Y-110)/107;
        for(int i=0;i<skills_count(p->cls);i++) if(skills_get(p->cls,i)->page==page){
            pi->skill_tree=PANEL_SELECT+(p->tree_page==page?p->tree_sel:i);
            break;
        }
    } else if(x>=px){
        int page=p->tree_page;
        if(page<1 || page>3) page=skills_count(p->cls)?skills_get(p->cls,0)->page:1;
        for(int i=0;i<skills_count(p->cls);i++){
            if(skills_get(p->cls,i)->page!=page) continue;
            int a,b,w,h;
            tree_entry_rect(p,page,i,&a,&b,&w,&h);
            if(x>=a && x<a+w && y>=b && y<b+h){
                pi->skill_tree=PANEL_SELECT+i;
                break;
            }
        }
    } else if(p->inv_page==PAGE_SKILLS && learn_id>=0 && learn_id==p->tree_sel &&
              x>=learn_left(width) && x<learn_left(width)+learn_width &&
              y>=learn_top && y<learn_top+58){
        pi->skill_tree=PANEL_LEARN+learn_id;
    }
    return 1;
}

static void touch_nav(InputState *in, int dx, int dy)
{
    PlayerInput *p=&in->player[0];
    const PauseMenu *pm=touch_pause();
    if(dx && !touch_menu && pm->paused && !pm->guide_open &&
       !pm->gameplay_open && !pm->graphics_open && !pm->settings_page &&
       !pm->loot_open && !pm->controls_open && !pm->assist_prompt) {
        int row=pm->pause_sel;
        if(dx<0){in->menu_back=p->back=1;return;}
        if(row==PAUSE_SETTINGS || row==PAUSE_GAMEPLAY || row==PAUSE_GRAPHICS ||
           row==PAUSE_SOUND || row==PAUSE_INTERFACE || row==PAUSE_CONTROLS || row==PAUSE_LOOT){
            in->confirm=p->action=1;return;
        }
    }
    if(dx<0) in->menu_left=p->nav_left=1;
    if(dx>0) in->menu_right=p->nav_right=1;
    if(dy<0) in->menu_up=p->nav_up=1;
    if(dy>0) in->menu_down=p->nav_down=1;
    in->name_dx=dx; in->name_dy=dy;
    in->any_press=1;
}

/* Match the bottom-anchored scaling of draw_hud_single. Route shortcuts
   through normal input so the LAN simulation sees the same panel change. */
static int touch_level_button(int x,int y,PlayerInput *pi)
{
    if(touch_hidden || touch_panel() || s_demo)return 0;
    const Player *owner=&s_pl[s_local[0]];
    if(owner->state>=PS_DYING)return 0;
    int source=hud_width(1);
    int dy=(104-HUD_PLUS_Y-HUD_PLUS_SIZE/2)*SCREEN_W/source;
    int radius=HUD_PLUS_SIZE*SCREEN_W/(2*source)+5;
    if(abs(y-(SCREEN_H-dy))>radius)return 0;
    int offset=(source-SCREEN_BASE_W)/2+HUD_PLUS_SIZE/2;
    if(owner->stat_points>0 && abs(x-(offset+HUD_PLUS_STATS)*SCREEN_W/source)<=radius)
        pi->stats_page=1;
    else if(owner->skill_points>0 && abs(x-(offset+HUD_PLUS_SKILLS)*SCREEN_W/source)<=radius)
        pi->skill_tree=1;
    else return 0;
    return 1;
}

/* One pointer owns a drag. A cancelled gesture never lifts a real item. */
static struct {
    int view, picking, prompt, source, x, y, down, moved;
    SDL_FingerID finger;
    Item snapshot;
} trade_ui;

static Player *trade_owner(void)
{
    Player *p=(!touch_menu && !touch_pause()->paused && s_num_local==1) ? &s_pl[s_local[0]] : NULL;
    int view=p && direct_trade(p) ? trade_view(p) : 0;
    if (trade_ui.view!=view) {
        memset(&trade_ui,0,sizeof trade_ui);
        trade_ui.view=view;
    }
    return view ? p : NULL;
}

static Item *trade_item(Player *p,int sel)
{
    if (sel<0 || sel>=INV_BELT0) return NULL;
    if (sel<SLOT_COUNT) return p->equip[sel].type ? &p->equip[sel] : NULL;
    int c=sel-INV_CELL0, i=bag_at(p,c%BAG_W,c/BAG_W);
    return i<0 ? NULL : &p->bag[i];
}

static int trade_same(Player *p,int sel)
{
    Item *it=trade_item(p,sel);
    return it && !memcmp(it,&trade_ui.snapshot,sizeof *it);
}

static int trade_hit(Player *p,int x,int y)
{
    for (int i=0;i<=INV_STATS;i++) {
        int a,b,w,h;
        if (i>=INV_BELT0 && i<INV_SORT) hud_belt_rect(p,i-INV_BELT0,&a,&b,&w,&h);
        else inv_entry_rect(p,i,&a,&b,&w,&h);
        if (x>=a && x<a+w && y>=b && y<b+h) return i;
    }
    return -1;
}

static void trade_key(int x,int y,int w,const char *label,int active)
{
    fb_fill_rect(x+1,y,w-2,42,active ? COL(R_GOLD,3) : COL(R_GRAY,1));
    draw_frame(x+1,y,w-2,42,active ? TIP_GOLD : COL(R_GOLD,9));
    text_in(x+4,y,w-8,42,tr(label),2,active ? TIP_GOLD : TIP_WHITE);
}

/* Use the same geometry for labels and hit testing. */
static int trade_bar(Player *p,int x,int y,int draw)
{
    const char *bag[]={"Move","Use","Drop","Identify","Town Portal"};
    const char *shop[]={p->shop_selling ? "Vender" : "Buy","Identify","Cerrar"};
    const char *smith[]={"<","Repair","EQUIPADO","All",">","Cerrar"};
    const char *confirm[]={"SÍ","NO"};
    int view=trade_ui.view, yesno=trade_ui.prompt || (view==3 && p->repair_confirm);
    const char **labels=yesno ? confirm : view==3 ? smith : view==2 ? shop : bag;
    int n=yesno ? 2 : view==3 ? 6 : view==2 ? 3 : 5;
    int w=yesno ? 320 : view==3 ? 600 : view==2 ? 480 : 730;
    if (w>SCREEN_W-8) w=SCREEN_W-8;
    int left=(SCREEN_W-w)/2, top=trade_ui.prompt ? SCREEN_H/2+6 : view==3 ? 430 : view==1 ? PANEL_Y+434 : PANEL_Y-45;
    for (int i=0;i<n;i++) {
        int a=left+i*w/n,b=left+(i+1)*w/n;
        if (draw) trade_key(a,top,b-a,labels[i],trade_ui.picking && !yesno && i==(view==2?1:3));
        else if (x>=a && x<b && y>=top && y<top+42) return i+(view==1 && !yesno);
    }
    return -1;
}

static void trade_ask(Player *p,int sel,int cmd)
{
    Item *it=trade_item(p,sel);
    if (!it || p->held.type) return;
    trade_ui.source=sel;
    memcpy(&trade_ui.snapshot,it,sizeof *it);
    trade_ui.prompt=cmd;
}

static void trade_tap(Player *p,PlayerInput *pi,int x,int y)
{
    int view=trade_ui.view, k=trade_bar(p,x,y,0);
    if (trade_ui.prompt) {
        if (k<0) return;
        if (!k && (trade_ui.prompt==TRADE_PORTAL || trade_same(p,trade_ui.source)))
            pi->skill_tree=trade_ui.prompt;
        trade_ui.prompt=trade_ui.picking=0;
        return;
    }
    if (view==3) {
        if (p->repair_confirm) {
            if (k==0) pi->action=1;
            if (k==1) pi->back=1;
        } else if (k==0) pi->nav_up=1;
        else if (k==1) pi->action=1;
        else if (k==2) pi->drop=1;
        else if (k==3) pi->button[3]=1;
        else if (k==4) pi->nav_down=1;
        else if (k==5) pi->back=1;
        else if (abs(x-SCREEN_W/2)<300 && y>=132 && y<332)
            pi->skill_tree=TRADE_REPAIR+(p->repair_sel>7?p->repair_sel-7:0)+(y-132)/25;
        return;
    }
    int sel=trade_hit(p,x,y);
    if (view==2 && k==2) { pi->back=1; return; }
    if (k==(view==2?1:4)) {
        if (!p->held.type) trade_ui.picking=!trade_ui.picking;
        return;
    }
    if (trade_ui.picking) {
        Item *it=trade_item(p,sel);
        if (it && items_unidentified(it)) trade_ask(p,sel,TRADE_ID+sel);
        return;
    }
    if (view==1) {
        if (k==1) pi->action=1;
        else if (k==2 && !p->held.type) {
            Item *it=cursor_item(p);
            if (it && items_unidentified(it)) trade_ask(p,p->inv_sel,TRADE_ID+p->inv_sel);
            else if (it && items_scroll_kind(it->type)==1) trade_ui.prompt=TRADE_PORTAL;
            else if (it && items_scroll_kind(it->type)==2) trade_ui.picking=1;
            else pi->drop=1;
        } else if (k==3) pi->automap=1;
        else if (k==5 && !p->held.type) trade_ui.prompt=TRADE_PORTAL;
        else if (sel>=0) pi->skill_tree=TRADE_SLOT+sel;
        return;
    }
    if (k==0) {
        if (!p->shop_selling) pi->skill_tree=TRADE_BUY;
        else if (p->inv_sel>=INV_CELL0 && p->inv_sel<INV_BELT0)
            trade_ask(p,p->inv_sel,TRADE_SELL+p->inv_sel-INV_CELL0);
        return;
    }
    if (sel>=0 && sel<INV_BELT0) { pi->skill_tree=TRADE_SLOT+sel; return; }
    int a=x-shop_px(p), b=y-PANEL_Y;
    if (a<0 || a>=320 || b<0) return;
    if (!p->gambling && b<30) { pi->skill_tree=TRADE_TAB+a/80; return; }
    if (!p->gambling && abs(b-SMITH_Y-16)<24 && vendor_repairs(units_id(p->dialog_npc))) {
        if (abs(a-SMITH_ONE_X-16)<25) pi->button[3]=1;
        else if (abs(a-SMITH_ALL_X-16)<25) pi->skill_tree=TRADE_REPAIR_ALL;
        return;
    }
    Item *list[SHOP_LIST_MAX];
    int col[SHOP_LIST_MAX],row[SHOP_LIST_MAX],n=shop_list(p,list,SHOP_LIST_MAX);
    shop_layout(list,n,col,row);
    ShopCtx ctx={shop_px(p),PANEL_Y,list,col,row};
    for (int i=0;i<n;i++) {
        int l,t,w,h;
        shop_rect_cb(&ctx,i,&l,&t,&w,&h);
        if (x>=l && x<l+w && y>=t && y<t+h) { pi->skill_tree=TRADE_STOCK+i; return; }
    }
}

static void trade_event(Player *p,PlayerInput *pi,const SDL_TouchFingerEvent *e,int x,int y)
{
    if (e->type==SDL_FINGERDOWN) {
        if (trade_ui.down || pi->skill_tree) return;
        int sel=trade_hit(p,x,y);
        Item *it=trade_item(p,sel);
        if (trade_ui.view==2 && !trade_ui.prompt && !trade_ui.picking && !p->gambling &&
            !p->held.type && sel>=INV_CELL0 && it) {
            trade_ui.down=1;
            trade_ui.moved=0;
            trade_ui.finger=e->fingerId;
            trade_ui.source=sel;
            trade_ui.x=x; trade_ui.y=y;
            memcpy(&trade_ui.snapshot,it,sizeof *it);
        } else trade_tap(p,pi,x,y);
    } else if (trade_ui.down && e->fingerId==trade_ui.finger) {
        if (abs(x-trade_ui.x)>9 || abs(y-trade_ui.y)>9) trade_ui.moved=1;
        if (trade_ui.moved) { trade_ui.x=x; trade_ui.y=y; }
        if (e->type!=SDL_FINGERUP) return;
        trade_ui.down=0;
        if (!trade_same(p,trade_ui.source) || p->held.type || pi->skill_tree) return;
        if (!trade_ui.moved) pi->skill_tree=TRADE_SLOT+trade_ui.source;
        else if (x>=shop_px(p)+16 && x<shop_px(p)+16+10*CELL &&
                 y>=PANEL_Y+63 && y<PANEL_Y+63+10*CELL)
            pi->skill_tree=TRADE_SELL+trade_ui.source-INV_CELL0;
    }
}

static void trade_draw(Player *p)
{
    int cx=SCREEN_W/2,cy=SCREEN_H/2;
    if (trade_ui.prompt) {
        char label[96],question[192];
        int portal=trade_ui.prompt==TRADE_PORTAL;
        if (!portal && !trade_same(p,trade_ui.source)) {
            trade_ui.prompt=trade_ui.picking=0;
            return;
        }
        const char *verb=portal ? "Town Portal" : trade_ui.prompt>=TRADE_ID ? "Identify" : "Vender";
        snprintf(question,sizeof question,"%s%s%s?",tr(verb),portal?"":" ",
                 portal?"":items_label(&trade_ui.snapshot,label,sizeof label));
        fb_fill_rect(cx-240,cy-59,480,120,COL(R_GRAY,1));
        draw_frame(cx-240,cy-59,480,120,TIP_GOLD);
        text_in(cx-228,cy-54,456,55,question,2,TIP_GOLD);
    } else if (trade_ui.picking) {
        for (int i=0;i<INV_BELT0;i++) {
            Item *it=trade_item(p,i);
            if (!it || !items_unidentified(it)) continue;
            int x,y,w,h;
            inv_entry_rect(p,i,&x,&y,&w,&h);
            if (i>=INV_CELL0) {
                if (trade_item(p,i-BAG_W)==it || (i>INV_CELL0 && trade_item(p,i-1)==it)) continue;
                w*=it->type->inv_w; h*=it->type->inv_h;
            }
            draw_frame(x,y,w,h,TIP_GOLD);
        }
        trade_key(cx-190,PANEL_Y+379,380,"Select an unidentified item",1);
    } else if (trade_ui.down && trade_ui.moved) {
        int w,h;
        items_inv_size(trade_ui.snapshot.type,&w,&h);
        draw_frame(shop_px(p)+16,PANEL_Y+63,10*CELL,10*CELL,TIP_GOLD);
        items_draw_item(&trade_ui.snapshot,trade_ui.x-w/2,trade_ui.y-h/2);
    }
    trade_bar(p,0,0,1);
}

/* The same rectangles drive rendering and hit tests on all five pages. */
static int book_key(int x,int y,int w,const char *label,int active,int tx,int ty,PlayerInput *pi)
{
    if (!pi) trade_key(x,y,w,label,active);
    return pi && tx>=x && tx<x+w && ty>=y && ty<y+42;
}

static void touch_book(Player *p,int tx,int ty,PlayerInput *pi)
{
    const char *names[]={"Inventario","Skills","Botones","Misiones","Mercenario","Cerrar"};
    const int pages[]={PAGE_INVENTORY,PAGE_SKILLS,PAGE_BUTTONS,PAGE_QUESTS,PAGE_MERC,-1};
    int page=p->inv_page==PAGE_STATS?PAGE_SKILLS:p->inv_page;
    int px=panel_x(p), x=tx-px,y=ty-PANEL_Y;
    if (pi && pi->skill_tree) return;
    for (int i=0;i<6;i++) {
        int a=SCREEN_W*i/6,w=SCREEN_W*(i+1)/6-a;
        if (i==4 && !p->merc_name) {
            if (!pi) {
                fb_fill_rect(a+1,PANEL_Y-44,w-2,42,COL(R_GRAY,1));
                text_in(a+4,PANEL_Y-44,w-8,42,tr(names[i]),2,COL(R_GRAY,7));
            }
        } else if (book_key(a,PANEL_Y-44,w,names[i],pages[i]==page,tx,ty,pi)) {
            if (i==5 && (trade_ui.picking || p->held.type)) {
                if (p->held.type) pi->back=1;
                trade_ui.picking=0;
            } else pi->skill_tree=BOOK_NAV+i;
            return;
        }
    }
    if (pi && ty<PANEL_Y) return;
    if (p->reading) {
        int w=reading_width(p), a=(px-w)/2, top=70+30+TALK_LINES*22+20;
        if (book_key(a,top,w/4,"<",0,tx,ty,pi)) pi->nav_left=1;
        if (book_key(a+w/4,top,w/2,"Cerrar",1,tx,ty,pi)) pi->back=1;
        if (book_key(a+w*3/4,top,w/4,">",0,tx,ty,pi)) pi->nav_right=1;
        if (pi && x>=265 && x<PANEL_W && y>=383 && y<432) pi->back=1;
        return;
    }
    if (page==PAGE_SKILLS) {
        if (pi) touch_points(tx,ty,pi);
    } else if (page==PAGE_QUESTS) {
        int act=p->qlog_act>0?p->qlog_act:1,state=0;
        if (p->qlog_sel>=0 && p->qlog_sel<quest_slots(act))
            quest_info(p,act,p->qlog_sel,&state);
        if (state && book_key(px+6,PANEL_Y+385,213,"Dialogue",0,tx,ty,pi)) pi->action=1;
        if (!pi || x<0 || x>=PANEL_W) return;
        if (y>=0 && y<34 && x>=5 && x<315) pi->skill_tree=BOOK_ACT+(x-5)/62;
        if (y>=34 && y<230 && x>=10 && x<310)
            pi->skill_tree=BOOK_QUEST+(y-34)/98*3+(x-10)/100;
        if (y>=383 && y<432 && x>=219) {
            if (x>=265) pi->back=1;
            else if (state) pi->action=1;
        }
    } else if (page==PAGE_BUTTONS) {
        if (pi && x>=0 && x<PANEL_W && y>=40 && y<40+37*NUM_BUTTONS)
            pi->skill_tree=BOOK_SLOT+(x>=PANEL_W/2)*NUM_BUTTONS+(y-40)/37;
        if (!p->btn_pick) return;
        int cand[64],n=button_candidates(p,cand,64),first=p->btn_list_sel-3;
        if (first>n-6) first=n-6;
        if (first<0) first=0;
        if (pi && x>=0 && x<PANEL_W && y>=250 && y<424)
            pi->skill_tree=BOOK_BIND+first+(y-250)/29;
        if (n>6) {
            if (book_key(px-92,PANEL_Y+250,86,"<",0,tx,ty,pi)) pi->nav_up=1;
            if (book_key(px-92,PANEL_Y+380,86,">",0,tx,ty,pi)) pi->nav_down=1;
        }
    } else if (page==PAGE_MERC) {
        int top=PANEL_Y+151;
        if (p->merc_pick) {
            if (book_key(10,top,150,"Equip",0,tx,ty,pi)) pi->action=1;
            if (book_key(160,top,150,"CANCELAR",0,tx,ty,pi)) pi->back=1;
        } else if (book_key(10,top,300,"Remove",0,tx,ty,pi)) pi->drop=1;
        if (!pi) return;
        for (int i=0;i<MERC_SLOTS;i++) {
            int a,b,w,h;
            merc_slot_rect_cb(p,i,&a,&b,&w,&h);
            if (tx>=a && tx<a+w && ty>=b && ty<b+h) pi->skill_tree=BOOK_MERC+i;
        }
        if (tx>=18 && tx<18+BAG_W*CELL && y>=28 && y<28+BAG_H*CELL)
            pi->skill_tree=BOOK_GEAR+(y-28)/CELL*BAG_W+(tx-18)/CELL;
    }
}

static Player *book_owner(void)
{
    if (touch_menu || touch_pause()->paused || s_num_local!=1) return NULL;
    Player *p=&s_pl[s_local[0]];
    return direct_book(p)?p:NULL;
}

void touch_event(InputState *in,const SDL_TouchFingerEvent *e)
{
    if(input_num_pads()) return;
    int x=(int)(e->x*SCREEN_W), y=(int)(e->y*SCREEN_H);
    Player *owner=trade_owner();
    Player *book=book_owner();
    if(book && (!owner || (y<PANEL_Y && !trade_ui.prompt && !trade_ui.down))){
        if(e->type==SDL_FINGERDOWN) touch_book(book,x,y,&in->player[0]);
        return;
    }
    if(owner){trade_event(owner,&in->player[0],e,x,y);return;}
    TouchKey b[TC_COUNT]={0};
    touch_layout(b);
    PlayerInput *p=&in->player[0];
    if(e->type!=SDL_FINGERDOWN){
        for(int i=0;i<TC_COUNT;i++){
            TouchFinger *f=&fingers[i];
            if(!f->held || f->id!=e->fingerId) continue;
            if(e->type==SDL_FINGERUP){
                f->held=0;
                if(i==TC_STICK) touch_dir=0;
            }else if(i==TC_SWIPE && abs(f->y-y)>22){
                touch_scroll=f->y>y?1.0f:-1.0f;
                touch_scroll_end=SDL_GetTicks()+180;
                f->y=y;
            }else if(i!=TC_SWIPE){f->x=x;f->y=y;}
        }
        return;
    }
    in->any_press=in->cinema_press=1;
    if(touch_points(x,y,p) || touch_level_button(x,y,p))return;
    int k=0;
    for(;k<TC_SWIPE;k++){
        int dx=x-b[k].x,dy=y-b[k].y,r=b[k].r;
        int rw=(k==TC_PAUSE || k==TC_BAG)?51:r;
        if(r && abs(dx)<=rw && abs(dy)<=r && (rw!=r || dx*dx+dy*dy<=r*r)) break;
    }
    if(!touch_panel() && k==TC_SWIPE){
        int dx=x-(SCREEN_W-139),dy=y-(SCREEN_H-251);
        if(abs(dx)<=37 && abs(dy)<=37)
            k=abs(dx)>abs(dy)?(dx>0?TC_USE:TC_DROP):(dy>0?TC_BACK:TC_PAGE);
    }
    if(fingers[k].held) return;
    fingers[k]=(TouchFinger){e->fingerId,1,x,y};
    if(k>=TC_USE && k<=TC_PAGE) p->button[k-TC_USE]=1;
    switch(k){
    case TC_STICK:
        if(touch_panel()){
            int dx=x-b[0].x,dy=y-b[0].y;
            if(dx*dx+dy*dy>=14*14){
                touch_dir=abs(dx)>abs(dy)?(dx>0?1:-1):(dy>0?2:-2);
                touch_nav(in,abs(touch_dir)==1?touch_dir:0,abs(touch_dir)==2?touch_dir/2:0);
                touch_repeat=SDL_GetTicks()+360;
            }
        }
        break;
    case TC_HIDE: touch_hidden=!touch_hidden;touch_cancel();break;
    case TC_USE: in->confirm=p->action=1;break;
    case TC_BACK: in->menu_back=p->back=1;break;
    case TC_DROP: in->menu_delete=p->drop=1;break;
    case TC_BANK: p->swap_skills|=SKILL_SWITCH_PRESSED;break;
    case TC_WEAPON: p->swap_weapons=1;break;
    case TC_PAUSE: in->start=1;in->local_pause_requests|=1;break;
    case TC_BAG: p->inventory=1;break;
    case TC_MAP: p->automap=1;break;
    case TC_LOOT: p->loot_cycle=1;break;
    case TC_RUN: p->sprint=1;break;
    case TC_PREV: in->guide_tab[0]=-1; in->mapping_button=5;p->potion_life=1;break;
    case TC_NEXT: in->guide_tab[0]=1; in->mapping_button=6;p->automap=1;break;
    case TC_LIFE: p->potion_life=1;break;
    case TC_MANA: p->potion_mana=1;break;
    case TC_SWIPE:
        if(!touch_panel()){
            for(int i=0;i<BELT_SLOTS;i++){
                int a,belt_y,width,height;
                hud_belt_rect(&s_pl[s_local[0]],i,&a,&belt_y,&width,&height);
                if(x>=a-2 && x<a+width+2 && y>=belt_y-10 && y<belt_y+height+8){
                    p->belt=i+1;
                    break;
                }
            }
        }
        if(touch_panel()){
            in->mouse_x=x;in->mouse_y=y;in->mouse_pressed=in->name_click=1;
        }
        break;
    }
}

void touch_poll(InputState *in,int reset)
{
    if(reset || input_num_pads()){touch_cancel();memset(&trade_ui,0,sizeof trade_ui);return;}
    if(touch_hidden && !touch_menu) return;
    PlayerInput *p=&in->player[0];
    Uint32 now=SDL_GetTicks();
    if(touch_scroll && (Sint32)(touch_scroll_end-now)>0)in->right_y[0]=touch_scroll;
    else touch_scroll=0;
    for(int i=0;i<4;i++) if(fingers[TC_USE+i].held)p->held[i]=1;
    if(fingers[TC_BANK].held)p->swap_skills|=SKILL_SWITCH_HELD;
    if(fingers[TC_RUN].held)p->sprint=1;
    if(!fingers[TC_STICK].held)return;
    TouchKey b[TC_COUNT]={0};
    touch_layout(b);
    int dx=fingers[TC_STICK].x-b[0].x,dy=fingers[TC_STICK].y-b[0].y;
    if(dx*dx+dy*dy<14*14){touch_dir=0;return;}
    if(touch_panel()){
        int dir=abs(dx)>abs(dy)?(dx>0?1:-1):(dy>0?2:-2);
        if(dir!=touch_dir || (Sint32)(now-touch_repeat)>=0){
            touch_nav(in,abs(dir)==1?dir:0,abs(dir)==2?dir/2:0);
            touch_repeat=now+(dir==touch_dir?140:360);
            touch_dir=dir;
        }
    }else{
        p->move_x=dx/64.f;p->move_y=dy/64.f;
    }
}

static void touch_disc(int x,int y,int r,int pressed)
{
    for(int i=-r;i<=r;i++){
        int half=(int)sqrtf((float)(r*r-i*i));
        int edge=abs(i)>=r-1?half:half-(int)sqrtf((float)((r-2)*(r-2)-i*i));
        fb_blend_rect(x-half,y+i,half*2+1,1,COL(R_GRAY,0),pressed?BLEND_75:BLEND_50);
        fb_blend_rect(x-half,y+i,edge+1,1,COL(R_GOLD,pressed?15:10),BLEND_75);
        fb_blend_rect(x+half-edge,y+i,edge+1,1,COL(R_GOLD,pressed?15:10),BLEND_75);
    }
}

/* Touch controls use the same skill art, active bank and cooldown as the HUD.
   Restore the corners so the skill stays inside the round hit area. */
static void touch_skill(const Player *p,int slot,int x,int y,int held)
{
    enum { R=33, D=2*R+1 };
    if(p->buttons[p->skill_set][slot]!=BTN_EMPTY){
        uint8_t prior[D*D];
        uint8_t *base=g_fb.px+(y-R)*SCREEN_W+x-R;
        for(int row=0;row<D;row++)memcpy(prior+row*D,base+row*SCREEN_W,D);
        draw_skill_art(p,p->skill_set,slot,x-R,y-R,D);
        if(held)fb_blend_rect(x-R,y-R,D,D,COL(R_GOLD,13),BLEND_25);
        for(int row=0;row<D;row++){
            int margin=R-(int)sqrtf((float)(R*R-(row-R)*(row-R)));
            memcpy(base+row*SCREEN_W,prior+row*D,margin);
            memcpy(base+row*SCREEN_W+D-margin,prior+row*D+D-margin,margin);
        }
    }
    static const int dx[]={-1,0,1,0},dy[]={0,-1,0,1};
    int cx=x+dx[slot]*48,cy=y+dy[slot]*48;
    const char *label=skill_button_name(slot);
    int ps=input_mapping_style()==PAD_PLAYSTATION && input_mapping_physical_index(slot)<4;
    int sc=font_fit(label,label[1]&&!ps?1:2,20);
    int w=font_width(label,sc);
    fb_ellipse(cx,cy,12,12,COL(R_GRAY,0));
    draw_button_hint(cx-(w<20?w:20)/2,cy-font_height(sc)/2,slot,2,20);
}

static void touch_stroke(int x,int y,int u,int v,uint8_t c)
{
    fb_line(x,y,u,v,c);
    fb_line(x+1,y,u+1,v,c);
    fb_line(x,y+1,u,v+1,c);
}

static void touch_symbol(int key,int x,int y,const Player *p)
{
    uint8_t c=COL(R_GOLD,15),dim=COL(R_GOLD,8);
    if(key==TC_MAP){
        for(int i=-15;i<=15;i++){
            int dy=abs((i+15)%20-10)/2;
            fb_vline(x+i,y-13+dy,y+9+dy,COL(R_GOLD,i< -5||i>=5?12:8));
        }
        fb_vline(x-5,y-13,y+9,c);
        fb_vline(x+5,y-8,y+14,c);
        fb_ellipse(x+7,y-4,4,4,COL(R_RED,14));
        fb_fill_rect(x-10,y+3,3,3,COL(R_GRAY,0));
        fb_fill_rect(x-5,y+1,3,3,COL(R_GRAY,0));
        fb_fill_rect(x,y-2,3,3,COL(R_GRAY,0));
    }else if(key==TC_RUN){
        int run=p->running;
        fb_ellipse(x+(run?7:2),y-14,4,4,c);
        touch_stroke(x+3,y-8,x-3,y+3,c);
        touch_stroke(x+2,y-8,x-7,y-9,c);
        touch_stroke(x-7,y-9,x-12,y-3,c);
        touch_stroke(x+3,y-8,x+9,y-1,c);
        touch_stroke(x+9,y-1,x+15,y-6,c);
        touch_stroke(x-3,y+3,x+7,y+(run?4:8),c);
        touch_stroke(x+7,y+(run?4:8),x+10,y+15,c);
        touch_stroke(x-3,y+3,x-9,y+11,c);
        touch_stroke(x-9,y+11,x-16,y+(run?8:15),c);
        if(run)touch_stroke(x-19,y+1,x-11,y+1,dim);
    }else if(key==TC_LOOT){
        for(int d=-1;d<=1;d+=2){
            int a=x+7*d;
            touch_stroke(a,y-14*d,a,y+14*d,c);
            touch_stroke(a-6,y+7*d,a,y+14*d,c);
            touch_stroke(a+6,y+7*d,a,y+14*d,c);
        }
    }else if(key==TC_BANK){
        /* Two curved arrowheads indicate the alternate set of four skills. */
        static const int arc[][2]={{-15,-2},{-13,-8},{-9,-12},{-3,-15},{4,-15},{10,-12},{15,-6}};
        for(int d=-1;d<=1;d+=2){
            for(int i=1;i<7;i++)
                touch_stroke(x+d*arc[i-1][0],y+d*arc[i-1][1],x+d*arc[i][0],y+d*arc[i][1],c);
            touch_stroke(x+15*d,y-6*d,x+15*d,y-15*d,c);
            touch_stroke(x+15*d,y-6*d,x+6*d,y-6*d,c);
        }
        font_draw_centered(x,y-font_height(1)/2,p&&p->skill_set?"II":"I",1,c);
    }else if(key==TC_WEAPON){
        int second=p&&p->weapon_set;
        font_draw_centered(x-11,y-font_height(2)/2,"I",2,second?dim:c);
        font_draw_centered(x+10,y-font_height(2)/2,"II",2,second?c:dim);
        fb_fill_rect(x+(second?2:-18),y+11,15,2,c);
    }
}

void touch_draw(int menu)
{
    static int prev_panel=-1;
    if(menu!=touch_menu){touch_cancel();touch_hidden=0;}
    touch_menu=menu;
    int panel=touch_panel();
    if(panel!=prev_panel){touch_cancel();prev_panel=panel;}
    if(input_num_pads()) return;
    Player *trade=trade_owner();
    Player *book=book_owner();
    if(trade || book){
        touch_cancel();
        if(book && !trade_ui.prompt) touch_book(book,0,0,NULL);
        if(trade) trade_draw(trade);
        return;
    }
    TouchKey b[TC_COUNT]={0};
    touch_layout(b);
    const Player *owner=menu?NULL:&s_pl[s_local[0]];
    for(int k=0;k<TC_LIFE;k++){
        int r=b[k].r,x=b[k].x,y=b[k].y;
        if(!r)continue;
        if(k==TC_STICK && panel){
            int d=r*2/3, radius=r-d;
            for(int j=-2;j<=2;j++) if(j){
                int dx=abs(j)==1?j:0,dy=abs(j)==2?j/2:0;
                int cx=x+dx*d,cy=y+dy*d;
                touch_disc(cx,cy,radius,touch_dir==j);
                for(int n=-10;n<=10;n++){
                    int offset=6-abs(n);
                    fb_fill_rect(cx+dx*offset+dy*n-2,cy+dy*offset+dx*n-2,5,5,COL(R_GOLD,14));
                }
            }
            continue;
        }
        if(k==TC_PAUSE || k==TC_BAG){
            fb_blend_rect(x-50,y-21,100,42,COL(R_GRAY,0),BLEND_75);
            draw_frame(x-50,y-21,100,42,COL(R_GOLD,9));
        }else touch_disc(x,y,r,fingers[k].held);
        if(k==TC_HIDE){
            fb_fill_rect(x-10,y-2,21,4,COL(R_GOLD,14));
            if(touch_hidden)fb_fill_rect(x-2,y-10,4,21,COL(R_GOLD,14));
        }else if(k==TC_BANK || k==TC_WEAPON || k==TC_MAP || k==TC_RUN || k==TC_LOOT){
            touch_symbol(k,x,y,owner);
        }else if(!panel && k>=TC_USE && k<=TC_PAGE){
            touch_skill(owner,k-TC_USE,x,y,fingers[k].held);
        }else if(k==TC_STICK){
            int dx=0,dy=0;
            if(fingers[k].held){
                dx=fingers[k].x-x;dy=fingers[k].y-y;
                float z=fmaxf(1,sqrtf((float)(dx*dx+dy*dy))/(r-24));
                dx=(int)(dx/z);dy=(int)(dy/z);
            }
            touch_disc(x+dx,y+dy,24,1);
        }else{
            int sc=font_fit(b[k].label,2,(k==TC_PAUSE||k==TC_BAG)?92:r*2-6);
            font_draw_centered(x,y-font_height(sc)/2,b[k].label,sc,COL(R_GOLD,fingers[k].held?15:13));
        }
    }
}
