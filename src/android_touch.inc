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
        b[TC_HIDE]=(TouchKey){202,h-94,23,touch_hidden?"+":"-"};
        if(touch_hidden) return;
        b[TC_PAUSE]=(TouchKey){w/2-58,h-98,25,tr("Menu")};
        b[TC_BAG]=(TouchKey){w/2+58,h-98,25,tr("Inventario")};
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

/* Direct selection is limited to offline solo. Reuse normal page handlers
   for spending points and validating prerequisites. */
static int touch_points(int x,int y,PlayerInput *pi)
{
    if(touch_menu || touch_pause()->paused || s_num_local!=1 || s_net_local || s_frame || s_demo) return 0;
    Player *p=&s_pl[s_local[0]];
    if(!p->inv_open || p->reading || p->assigning || (p->inv_page!=PAGE_STATS && p->inv_page!=PAGE_SKILLS)) return 0;
    if(x>=112 && x<=169 && p->stat_points>0)
        for(int i=0;i<4;i++) if(abs(y-PANEL_Y-k_attr_y[i]-8)<=25){
            p->inv_page=PAGE_STATS;
            p->stat_sel=i;
            pi->action=1;
            return 1;
        }
    if(x>=panel_x(p)+227 && y>=PANEL_Y+110 && y<PANEL_Y+431){
        int page=3-(y-PANEL_Y-110)/107;
        for(int i=0;i<skills_count(p->cls);i++) if(skills_get(p->cls,i)->page==page){
            p->inv_page=PAGE_SKILLS;
            if(p->tree_page!=page) p->tree_sel=i;
            p->tree_page=page;
            break;
        }
        return 1;
    }
    int page=p->tree_page;
    if(page<1 || page>3) page=skills_count(p->cls)?skills_get(p->cls,0)->page:1;
    for(int i=0;i<skills_count(p->cls);i++){
        int a,b,w,h;
        tree_entry_rect(p,page,i,&a,&b,&w,&h);
        if(x>=a && x<a+w && y>=b && y<b+h){
            p->inv_page=PAGE_SKILLS;
            p->tree_sel=i;
            p->tree_page=page;
            return 1;
        }
    }
    return 0;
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

void touch_event(InputState *in,const SDL_TouchFingerEvent *e)
{
    if(input_num_pads()) return;
    int x=(int)(e->x*SCREEN_W), y=(int)(e->y*SCREEN_H);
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
    if(touch_level_button(x,y,p))return;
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
        if(touch_points(x,y,p)) break;
        if(touch_panel()){
            in->mouse_x=x;in->mouse_y=y;in->mouse_pressed=in->name_click=1;
        }
        break;
    }
}

void touch_poll(InputState *in,int reset)
{
    if(reset || input_num_pads()){touch_cancel();return;}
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
