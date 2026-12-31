/* One small light grid shared by all viewports. No world state, RNG or full-size
   colour buffer. Palette indices are resolved before HUD and text are drawn. */
/* Four independent 16-bit lanes. Interpolation weights sum to 64, so
   neighbouring channels never carry into each other. */
typedef struct { uint64_t tint; unsigned level; } LightCell;

static LightCell s_grid[AT_ROWS][AT_COLS];
/* Palette lookup for 125 RGB combinations. Neutral light preserves palette indices. */
static uint8_t s_rgb_tint[125][256];
static uint32_t s_atmos_palette[256];
static void atmosphere_palette(void)
{
    if (!memcmp(s_atmos_palette,g_fb.pal,sizeof s_atmos_palette)) return;
    memcpy(s_atmos_palette,g_fb.pal,sizeof s_atmos_palette);
    for (int i=0;i<125;i++) {
        int c[3]={i/25,i/5%5,i%5};
        int mean=c[0]+c[1]+c[2];
        for (int p=0;p<256;p++) {
            if (c[0]==c[1] && c[1]==c[2]) { s_rgb_tint[i][p]=p; continue; }
            unsigned rgb=g_fb.pal[p],out=0;
            int lum=((rgb>>16)&255)+((rgb>>8)&255)+(rgb&255);
            for (int k=0;k<3;k++) {
                int channel=(rgb>>(16-8*k))&255;
                channel+=(3*c[k]-mean)*7*(lum<120?lum:120)/120;
                out=out*256+(channel<0?0:channel>255?255:channel);
            }
            s_rgb_tint[i][p]=(uint8_t)fb_nearest_color(out);
        }
    }
}

/* Remove neutral intensity, which is already handled by the brightness grid. */
static uint64_t spectrum(int rgb)
{
    int r=(rgb>>16)&255,g=(rgb>>8)&255,b=rgb&255;
    int low=r<g?r:g;
    if (b<low) low=b;
    return (uint64_t)(r-low) | ((uint64_t)(g-low)<<16) | ((uint64_t)(b-low)<<32);
}

enum { OCC_SIDE=256 };
static unsigned char s_occluders[OCC_SIDE*OCC_SIDE];
static int s_occ_left,s_occ_top;
static int object_shade(int x,int y)
{
    x-=s_occ_left; y-=s_occ_top;
    return (unsigned)x<OCC_SIDE && (unsigned)y<OCC_SIDE && s_occluders[y*OCC_SIDE+x];
}

/* The map and the object layer are read many times per ray. Resolve each
   visited subtile once per view, even when several lights overlap. */
static unsigned char s_blockers[OCC_SIDE*OCC_SIDE];
static inline int blocker_bits(int x,int y)
{
    unsigned col=x-s_occ_left,row=y-s_occ_top;
    if (col>=OCC_SIDE || row>=OCC_SIDE)
        return !!(map_coll(&s_map,x,y)&(COLL_VISIBLE|COLL_DOOR));
    unsigned k=row*OCC_SIDE+col;
    if (!s_blockers[k])
        s_blockers[k]=4 | (s_occluders[k]<<1) | !!(map_coll(&s_map,x,y)&(COLL_VISIBLE|COLL_DOOR));
    return s_blockers[k];
}
static int shadow_blocked(int x,int y,int objects)
{
    return blocker_bits(x,y)&(objects?3:1);
}

static int atmosphere_hue(int rgb)
{
    int r=rgb>>16,g=(rgb>>8)&255,b=rgb&255;
    if (r>b+20 && r>=g) return 1;
    if (g>r+16 && g>b+16) return 3;
    if (b>g+18 && r>g+18) return 4;
    return b>r+16 ? 2 : 0;
}

/* Trace a fan from the interpolated position, crossing actual subtile edges.
   Each side of the screen-space unit square gets 64 directions. */
typedef struct { float distance,second,weight; } ShadowRay;
static void shadow_fan(float wx,float wy,int radius,ShadowRay hit[256])
{
    int inside=object_shade((int)wx,(int)wy);
    for (int i=0;i<256;i++) {
        int objects=!inside;
        /* Half-bin offset avoids rays exactly parallel to subtile walls. */
        float t=(i%64+.5f)/32.f-1.f, vx,vy;
        int side=i/64;
        screen_dir_to_world(side==0?t:side==1?1.f:side==2?-t:-1.f,
                            side==0?-1.f:side==1?t:side==2?1.f:-t,&vx,&vy);
        int x=(int)floorf(wx),y=(int)floorf(wy);
        float dx=vx?1.f/fabsf(vx):1e9f,dy=vy?1.f/fabsf(vy):1e9f;
        float nx=vx?(vx>0?x+1-wx:wx-x)*dx:1e9f;
        float ny=vy?(vy>0?y+1-wy:wy-y)*dy:1e9f;
        hit[i]=(ShadowRay){radius+32.f,radius+32.f,0.f};
        while (nx<radius || ny<radius) {
            float d=nx<ny?nx:ny;
            if (nx==d) { x+=vx>0?1:-1; nx+=dx; }
            if (ny==d) { y+=vy>0?1:-1; ny+=dy; }
            if (!objects && !object_shade(x,y)) objects=1;
            if (shadow_blocked(x,y,objects)) {
                /* A ray grazing a corner only crosses a sliver of wall.
                   Keep tracing so a solid wall behind it still blocks light. */
                float length=(nx<ny?nx:ny)-d;
                if (!hit[i].weight) hit[i].distance=d;
                else if (d-hit[i].distance>8.f) {
                    hit[i].second=d;
                    break;
                }
                /* For shallow rays, feather only exposed edges of a door jamb. */
                float opacity=length/6.f;
                if (opacity>1.f) opacity=1.f;
                float mid=d+length*.5f;
                float u=wx-x+mid*vx, v=wy-y+mid*vy;
                if ((u<.18f || u>.82f) &&
                    !shadow_blocked(x+(u<.5f?-1:1),y,objects))
                    opacity*=fminf(u,1.f-u)/.18f;
                if ((v<.18f || v>.82f) &&
                    !shadow_blocked(x,y+(v<.5f?-1:1),objects))
                    opacity*=fminf(v,1.f-v)/.18f;
                if (opacity>0) hit[i].weight+=opacity;
                if (hit[i].weight>=1.f) {
                    hit[i].weight=1.f;
                    break;
                }
            }
        }
    }
}

/* Feather across the opening and along the wall. Only light is filtered. */
static float shadow_amount(const ShadowRay hit[256],int x,int y)
{
    int horizontal=abs(x)>abs(y);
    float major=horizontal?abs(x):abs(y);
    float angle=horizontal?(x>0?96.f:224.f)+32.f*y/x:(y>0?160.f:32.f)-32.f*x/y;
    angle+=255.5f;
    int index=(int)angle;
    float f=angle-index, sum=0;
    for (int k=-3;k<=4;k++) {
        ShadowRay ray=hit[(index+k+256)&255];
        float behind=(major+6.f-ray.distance)/24.f;
        if (behind>0) {
            float distant=(major+6.f-ray.second)/24.f;
            float amount=ray.weight*(behind<1.f?behind:1.f);
            if (distant>0) amount+=(1.f-ray.weight)*(distant<1.f?distant:1.f);
            sum+=(4.f-fabsf(k-f))*amount;
        }
    }
    return sum/16.f;
}

/* Reuse the visibility fan, never the light itself. Compare the exact
   nearby collision and object cells so doors and destructibles update
   immediately. Maximum extent of a ray is radius*(1/16+1/32) subtiles. */
enum { FAN_SLOTS=48, FAN_SIDE=53 };
typedef struct {
    ShadowRay rays[256];
    unsigned char cells[FAN_SIDE*FAN_SIDE];
    float wx,wy;
    int reach;
    unsigned stamp;
} FanCache;
static const ShadowRay *fixture_fan(float wx,float wy,int radius)
{
    static FanCache slots[FAN_SLOTS];
    static unsigned clock;
    int reach=(radius+63)&~63;
    int span=reach*3/32+2, side=2*span+1;
    int left=(int)floorf(wx)-span, top=(int)floorf(wy)-span;
    FanCache *f=slots;
    for (int i=0;i<FAN_SLOTS;i++) {
        FanCache *it=&slots[i];
        if (it->reach==reach && it->wx==wx && it->wy==wy) { f=it; break; }
        if (it->stamp<f->stamp) f=it;
    }
    unsigned char cells[FAN_SIDE*FAN_SIDE];
    for (int j=0;j<side;j++) for (int i=0;i<side;i++)
        cells[j*side+i]=blocker_bits(left+i,top+j);
    f->stamp=++clock;
    if (f->reach!=reach || f->wx!=wx || f->wy!=wy || memcmp(f->cells,cells,side*side)) {
        memcpy(f->cells,cells,side*side);
        f->wx=wx; f->wy=wy; f->reach=reach;
        shadow_fan(wx,wy,reach,f->rays);
    }
    return f->rays;
}

static void light_pool(int x,int y,int radius,int rgb,float strength,float wx,float wy,int block)
{
    if (radius<=0 || x < -radius || y < -radius || x>SCREEN_W+radius || y>SCREEN_H+radius) return;
    x+=s_grid_pad_x;
    y+=s_grid_pad_y;
    uint64_t channels=spectrum(rgb);
    int left=(x-radius)/AT_STEP, top=(y-radius)/AT_STEP;
    int right=(x+radius)/AT_STEP, bottom=(y+radius)/AT_STEP;
    if (left<0) left=0;
    if (top<0) top=0;
    if (right>=AT_COLS) right=AT_COLS-1;
    if (bottom>=AT_ROWS) bottom=AT_ROWS-1;
    int rr=radius*radius;
    ShadowRay scratch[256];
    const ShadowRay *hit=scratch;
    /* Player lights cast in Classic too. Wall fixtures may sit in solid cells. */
    int occlude=block==2 || (block && s_atmosphere==FX_ENHANCED &&
        !(map_coll(&s_map,(int)wx,(int)wy)&(COLL_VISIBLE|COLL_DOOR)));
    int nearest=radius+32;
    if (occlude) {
        if (block==1 && radius<=256) hit=fixture_fan(wx,wy,radius);
        else shadow_fan(wx,wy,radius,scratch);
        for (int i=0;i<256;i++)
            if (hit[i].distance<nearest) nearest=(int)hit[i].distance;
        /* Before the first blocker the entire eight-ray filter is zero. */
        nearest-=6;
        if (nearest>=radius) occlude=0;
    }
    for (int gy=top;gy<=bottom;gy++) {
        int dy=gy*AT_STEP-y;
        int yy=dy*dy*2;
        if (yy>=rr) continue;
        for (int gx=left;gx<=right;gx++) {
            int dx=gx*AT_STEP-x, d=dx*dx+yy;
            if (d>=rr) continue;
            float fall=1.f-(float)d/rr;
            fall*=fall*strength;
            /* Floors receive full local light. Roofs shield it; a wall
               facing the source catches more than its opposite face. */
            if (s_have_surface && s_surface[gy][gx]) {
                int sample=s_surface[gy][gx],face=sample>>6;
                float loss=.78f;
                if (face) {
                    int horizontal=face==1 ? dx : -dx;
                    float incidence=(float)(horizontal-2*dy)/(abs(dx)+2*abs(dy)+AT_STEP);
                    loss=.4f-.38f*incidence;
                }
                fall*=1.f-loss*((sample&63)/32.f);
            }
            if (occlude && d>900 && (abs(dx)>nearest || abs(dy)>nearest)) {
                float edge=fminf(1.f,(d-900)/4800.f);
                fall*=1.f-.75f*shadow_amount(hit,dx,dy)*edge*edge*(3.f-2.f*edge);
            }
            LightCell *v=&s_grid[gy][gx];
            /* Screen blend into the remaining headroom, with 8 fractional bits. */
            v->level+=(unsigned)((31*256-v->level)*fall+.5f);
            if (channels) for (int shift=0;shift<=32;shift+=16) {
                unsigned prior=(v->tint>>shift)&255;
                unsigned c=(channels>>shift)&255;
                v->tint+=(uint64_t)((255-prior)*fall*(c/255.f)+.5f)<<shift;
            }
        }
    }
}

static inline uint8_t lit_pixel(uint8_t pixel,uint64_t p)
{
    unsigned index=25*((p>>12)&7)+5*((p>>28)&7)+((p>>44)&7);
    return s_rgb_tint[index][g_light[p>>59][pixel]];
}

/* Four packed 16-bit lanes. Even after 8x8 interpolation and ordered
   rounding, each component fits in its lane. Keep two rows hot in L1. */
static void atmosphere_apply(float night,int ox,int oy)
{
    static const unsigned char bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    uint64_t bias[4][8],row[2][AT_COLS];
    ox+=s_grid_pad_x;
    oy+=s_grid_pad_y;
    for (int j=0;j<4;j++) for (int i=0;i<8;i++) {
        unsigned q=bayer[(j-oy)&3][(i-ox)&3]*2+1;
        bias[j][i]=((uint64_t)(q*64)<<48)+0x000100010001ULL*((32-q)*128);
    }
    int w=SCREEN_W+s_grid_pad_x,h=SCREEN_H+s_grid_pad_y;
    int cool=(int)(night*1024.f);
    for (int gy=0;gy<=(h+7)/8;gy++) {
        uint64_t *b=row[gy&1], *a=row[1-(gy&1)];
        for (int gx=0;gx<=(w+7)/8;gx++) {
            LightCell v=s_grid[gy][gx];
            unsigned blue=(v.tint>>32)&255;
            if (cool && v.level<23*256) {
                blue+=cool*(23*256-v.level)/(6*256*64);
                if (blue>255) blue=255;
            }
            b[gx]=((uint64_t)((v.level+4)>>3)<<48)|((uint64_t)blue<<32)|(uint32_t)v.tint;
        }
        if (!gy) continue;
        for (int j=0;j<8;j++) {
            int y=(gy-1)*8+j-s_grid_pad_y;
            if (y<0) continue;
            if (y>=SCREEN_H) break;
            const uint64_t *noise=bias[j&3];
            uint64_t right=a[0]*(8-j)+b[0]*j;
            for (int x=0;x<w;x+=8) {
                int start=x ? 0 : s_grid_pad_x;
                uint8_t *px=g_fb.px+y*SCREEN_W+(x+start-s_grid_pad_x);
                int col=x/8+1, n=w-x<8?w-x:8;
                uint64_t left=right;
                right=a[col]*(8-j)+b[col]*j;
                uint64_t delta=right-left, value=left*8+delta*start;
                const uint64_t *dither=noise+start;
                n-=start;
                if (!((left|right)&0x0000ffffffffffffULL)) {
                    if (!delta && !(value&(2047ULL<<48))) {
                        unsigned k=value>>59;
                        if (k==31) continue;
                        const uint8_t *shade=g_light[k];
                        if (n==8) {
                            for (int i=0;i<8;i++) px[i]=shade[px[i]];
                        } else for (int i=0;i<n;i++) px[i]=shade[px[i]];
                    } else if (n==8) {
                        for (int i=0;i<8;i++,value+=delta)
                            px[i]=g_light[(value+noise[i])>>59][px[i]];
                    } else for (int i=0;i<n;i++,value+=delta)
                        px[i]=g_light[(value+dither[i])>>59][px[i]];
                } else if (n==8) {
                    for (int i=0;i<8;i++,value+=delta)
                        px[i]=lit_pixel(px[i],value+noise[i]);
                } else for (int i=0;i<n;i++,value+=delta)
                    px[i]=lit_pixel(px[i],value+dither[i]);
            }
        }
    }
}

static void precipitation(Climate c,float cx,float cy,float seconds)
{
    if (c.storm<=0) return;
    double start=s_mem_enabled?wall_ms():0;
    int drops=(int)(SCREEN_W*SCREEN_H*c.storm/(s_atmosphere==FX_ENHANCED?2900.f:4900.f));
    if (c.snow) drops*=2;
    float wind=sinf(seconds*.83f)+.45f*sinf(seconds*1.91f);
    float squall=c.snow ? c.storm*c.storm*(.5f+.5f*sinf(seconds*.41f)) : 0;
    drops+=(int)(drops*.35f*squall);
    int gust=(int)(((c.snow?16.f:7.f)*wind+32.f*squall)*c.storm);
    for (int i=0;i<drops;i++) {
        unsigned h=(i+1u)*2654435761u;
        h^=h>>16; h*=2246822519u;
        int speed=c.snow?36+(h&31):390+(h&127);
        int drift=gust+(c.snow?(int)(11*sinf(seconds+(h&127))):0);
        int w=SCREEN_W+12,height=SCREEN_H+16;
        int x=((int)(h&4095)-(int)cx-(int)fmodf(seconds*(speed/4),w)+drift)%w;
        int y=((int)((h>>12)&4095)-(int)cy+(int)fmodf(seconds*speed,height))%height;
        x=(x+w)%w; y=(y+height)%height;
        float wx,wy;
        screen_dir_to_world(x-SCREEN_W/2+cx,y-SCREEN_H/2+cy,&wx,&wy);
        int tx=(int)(wx/TILE_SUB),ty=(int)(wy/TILE_SUB);
        if (has_roof(&s_map,tx,ty) || roof_wall_hidden(&s_map,1,tx,ty)) continue;
        int covered=0;
        for (int k=0;k<s_num_local;k++) covered |= roof_hidden(&s_roof_hide[s_local[k]],tx,ty);
        if (covered) continue;
        if (c.snow) {
            int mode=(i%3)==0?BLEND_75:BLEND_50;
            fb_soft_line(x,y,x+(i&1),y+1,COL(R_GRAY,15),mode);
            if (!(i%3)) fb_soft_line(x+1,y,x+1,y+1,COL(R_GRAY,15),mode);
        }
        else {
            fb_soft_line(x,y,x-2+(int)lroundf(wind),y+7+(i&3),COL(R_GRAY,14),BLEND_25);
            /* Reuse a sparse subset of the rain seeds as ground impacts.
               Pin each impact to world pixels for its short lifetime. */
            if (s_atmosphere==FX_ENHANCED && (i%4)==0) {
                int clock=(int)(seconds*25)+(int)(h%41);
                int age=clock%23;
                if (age<4) {
                    unsigned seed=h+((unsigned)clock/23)*2246822519u;
                    int ix=(int)(seed%w)-(int)cx, iy=(int)((seed>>12)%height)-(int)cy;
                    ix=(ix%w+w)%w; iy=(iy%height+height)%height;
                    screen_dir_to_world(ix-SCREEN_W/2+cx,iy-SCREEN_H/2+cy,&wx,&wy);
                    tx=(int)(wx/TILE_SUB); ty=(int)(wy/TILE_SUB);
                    if (has_roof(&s_map,tx,ty) || roof_wall_hidden(&s_map,1,tx,ty) ||
                        shadow_blocked((int)wx,(int)wy,1) || !map_floor(&s_map,0,tx,ty)) continue;
                    int mode=age<2?BLEND_37:BLEND_12;
                    fb_soft_line(ix-age-1,iy,ix-age,iy-(age==1),COL(R_GRAY,14),mode);
                    fb_soft_line(ix+age,iy,ix+age+1,iy-(age==1),COL(R_GRAY,14),mode);
                }
            }
        }
    }
    if (s_mem_enabled && drops) {
        s_rain_ms+=wall_ms()-start;
        ++s_wet_frames;
    }
}

/* Rank by projected area and distance. Keep stable order on equal scores.
   Defer shadow work until we know which lights actually fit the budget. */
typedef struct {
    int x,y,r,rgb;
    float strength,wx,wy,score;
} SceneLight;

static void light_candidate(SceneLight *list,int *n,int cap,SceneLight v)
{
    if (v.r<=0) return;
    float dx=v.x-SCREEN_W*.5f,dy=v.y-SCREEN_H*.5f;
    float rr=(float)v.r*v.r;
    v.score=rr/(rr+dx*dx+dy*dy+4096.f);
    int slot=*n;
    if (slot==cap) {
        slot=0;
        for (int j=1;j<cap;j++) if (list[j].score<list[slot].score) slot=j;
        if (v.score<=list[slot].score) return;
    } else ++*n;
    list[slot]=v;
}

static void light_batch(const SceneLight *list,int n,int block)
{
    for (int j=0;j<n;j++) {
        const SceneLight *v=&list[j];
        light_pool(v->x,v->y,v->r,v->rgb,v->strength,v->wx,v->wy,block);
    }
}

/* Connected rooms can share a map while using different light levels.
   Blend across the actual boundary in world space, independently of who
   owns the viewport. Only inspect levels within reach of the viewport. */
typedef struct { int x0,y0,x1,y1; } LightRegion;
static float region_weight(LightRegion r,float x,float y)
{
    float d=fminf(fminf(x-r.x0,r.x1-x),fminf(y-r.y0,r.y1-y));
    float t=fminf(1.f,fmaxf(0.f,.5f+d/8.f));
    return t*t*(3.f-2.f*t);
}

static int ambient_level(const Level *lv,Climate c,int dark)
{
    int grow=0;
    if (dark && den_lit(lv,&grow)) dark=0;
    int base=dark ? 4+lv->ambient_intensity/9 : 31-(int)(13*c.night+7*c.storm);
    if (!dark && lv->ambient_intensity>0) base=13+lv->ambient_intensity/10-(int)(8*c.night+5*c.storm);
    if (grow) base+=(31-base)*grow/DEN_LIGHT_TICKS;
    base+=c.flash*2;
    return base<3?3:base>31?31:base;
}

static int light_connected(int a,int b)
{
    if (a==b) return 1;
    if (!world_zone_loaded(b)) return 0;
    for (int i=0;i<world_link_count();i++) {
        const WorldLink *l=world_link(i);
        if ((l->a==a && l->b==b) || (l->b==a && l->a==b)) return 1;
    }
    return 0;
}

static void atmosphere_draw(float cx,float cy,const float *sx,const float *sy,float alpha)
{
    const Level *lv=s_pl[s_local[0]].level;
    if (!lv) return;
    double grid_start=s_mem_enabled?wall_ms():0;
    Climate c=climate_at(lv);
    int dark=level_dark(lv);
    int base=ambient_level(lv,c,dark);
    atmosphere_palette();
    float center_x,center_y;
    screen_dir_to_world(cx,cy,&center_x,&center_y);
    float reach=SCREEN_W/64.f+SCREEN_H/32.f+6.f;
    LightRegion regions[16];
    int count=0;
    const Level *outside=dark?NULL:lv, *inside=dark?lv:NULL;
    for (int i=0;i<world_level_count();i++) {
        const Level *other=world_level(i);

        LightRegion r={other->x0*TILE_SUB,other->y0*TILE_SUB,other->x1*TILE_SUB,other->y1*TILE_SUB};
        if (center_x+reach<r.x0 || center_x-reach>r.x1 ||
            center_y+reach<r.y0 || center_y-reach>r.y1) continue;
        if (!light_connected(lv->zone,other->zone)) continue;
        if (level_dark(other)) {
            if (!inside) inside=other;
            if (count<16) regions[count++]=r;
        } else if (!outside) outside=other;
    }
    int mixed=inside && outside && count;
    if (mixed) c=climate_at(outside);
    s_occ_left=(int)center_x-OCC_SIDE/2;
    s_occ_top=(int)center_y-OCC_SIDE/2;
    memset(s_blockers,0,sizeof s_blockers);
    units_shadow_grid(s_occluders,OCC_SIDE,s_occ_left,s_occ_top);
    uint64_t ambient=spectrum(lv->ambient_rgb);
    int ox=SCREEN_W/2-(int)lroundf(cx),oy=SCREEN_H/2-(int)lroundf(cy);
    float indoor=dark?1.f:0.f;
    if (mixed) {
        int out=ambient_level(outside,c,0), in=ambient_level(inside,(Climate){0},1);
        uint64_t a=spectrum(outside->ambient_rgb), b=spectrum(inside->ambient_rgb);
        for (int y=0;y<=(SCREEN_H+s_grid_pad_y+7)/8;y++) for (int x=0;x<=(SCREEN_W+s_grid_pad_x+7)/8;x++) {
            float wx,wy,weight=0;
            screen_dir_to_world(x*8-ox-s_grid_pad_x,y*8-oy-s_grid_pad_y,&wx,&wy);
            for (int k=0;k<count;k++) weight=fmaxf(weight,region_weight(regions[k],wx,wy));
            unsigned m=(unsigned)(weight*256.f+.5f);
            uint64_t tint=((a*(256-m)+b*m)>>8)&0x00ff00ff00ffULL;
            s_grid[y][x]=(LightCell){tint,out*(256-m)+in*m};
        }
        indoor=0;
        for (int k=0;k<count;k++) indoor=fmaxf(indoor,region_weight(regions[k],center_x,center_y));
        c.storm*=1.f-indoor;
    } else {
        for (int y=0;y<=(SCREEN_H+s_grid_pad_y+7)/8;y++) for (int x=0;x<=(SCREEN_W+s_grid_pad_x+7)/8;x++)
            s_grid[y][x]=(LightCell){ambient,base*256};
    }
    float seconds=(s_ticks+alpha)/TICK_RATE;
    for (int i=0;i<s_num_players;i++) {
        const Player *p=&s_pl[i];
        if (p->net_departed || !p->level || !light_connected(lv->zone,p->level->zone)) continue;
        float shade=indoor;
        if (mixed) {
            shade=0;
            for (int k=0;k<count;k++) shade=fmaxf(shade,region_weight(regions[k],p->x,p->y));
        }
        int radius=235+(int)(105*shade)+p->bonus[STAT_LIGHT]*16;
        if (radius<140) radius=140;
        if (radius>500) radius=500;
        float lx,ly;
        screen_dir_to_world(sx[i],sy[i],&lx,&ly);
        light_pool(ox+(int)lroundf(sx[i]),oy+(int)lroundf(sy[i])-22,radius,0,1.f,lx,ly,2);
    }
    float wx,wy,x,y;
    if (bossfx_light(&wx,&wy)) {
        iso_to_screen(wx,wy,&x,&y);
        light_pool(ox+x,oy+y-30,300,0xff963a,1.f,wx,wy,0);
    }
    SceneLight list[48];
    int nlight=0,budget=s_atmosphere==FX_ENHANCED?48:24;
    for (int i=0;i<units_count();i++) {
        int rgb,obj,r=units_emitter(i,&rgb,&obj);
        if (r<=0) continue;
        units_position(i,alpha,&wx,&wy);
        iso_to_screen(wx,wy,&x,&y);
        int px=ox+(int)lroundf(x),py=oy+(int)lroundf(y)-(obj?19:35);
        int radius=obj?10*r:r*17;
        if (px< -radius-10 || py< -radius-10 || px>SCREEN_W+radius+10 || py>SCREEN_H+radius+10) continue;
        float strength=1.f;
        if (obj==2) {
            float wave=sinf(seconds*2.7f+wx-wy);
            strength=.87f+.12f*wave;
            radius+=(int)lroundf(radius*(.10f+.065f*wave));
        }
        else if (obj && atmosphere_hue(rgb)==1) {
            /* Stable world phase, independent of render order and game RNG. */
            float phase=wx*1.73f+wy*3.13f;
            float pulse=.57f*sinf(seconds*3.4f+phase)+.29f*sinf(seconds*5.7f-phase)
                       +.14f*sinf(seconds*12.3f+2.f*phase);
            radius+=(int)lroundf(radius*.19f+fminf(radius*.16f,28.f)*pulse);
            strength=.84f+.16f*pulse;
            if (((rgb>>16)&255) > 180 && (rgb&255)>90)
                rgb=(rgb&0xffff00)|((rgb&255)*3/4);
        }
        light_candidate(list,&nlight,budget,(SceneLight){px,py,radius,rgb,strength,wx,wy,0});
    }
    light_batch(list,nlight,1);
    nlight=0;
    budget=s_atmosphere==FX_ENHANCED?32:16;
    for (int i=0;i<missiles_capacity();i++) {
        const Missile *m=missiles_get(i);
        int r=m?missiles_light(m):0;
        if (r<=0) continue;
        missiles_position(i,alpha,&wx,&wy);
        iso_to_screen(wx,wy,&x,&y);
        int flicker, rgb=missiles_rgb(m,&flicker);
        int radius=r*19+(int)(2*flicker*sinf(seconds*22+i));
        int px=ox+(int)lroundf(x),py=oy+(int)lroundf(y)-20-(int)m->z;
        if (px< -radius || py< -radius || px>SCREEN_W+radius || py>SCREEN_H+radius) continue;
        light_candidate(list,&nlight,budget,(SceneLight){px,py,radius,rgb,.72f,wx,wy,0});
    }
    light_batch(list,nlight,0);
    float ax[64],ay[64];
    int radius[64],rgb[64];
    int n=overlays_lights(ax,ay,radius,rgb,64,overlay_pos);
    for (int i=0;i<n;i++) {
        iso_to_screen(ax[i],ay[i],&x,&y);
        light_pool(ox+x,oy+y-20,radius[i]*17,rgb[i],.72f,ax[i],ay[i],0);
    }
    double apply_start=s_mem_enabled?wall_ms():0;
    if (s_mem_enabled) s_grid_ms+=apply_start-grid_start;
    atmosphere_apply(c.night*(1.f-indoor),ox,oy);
    if (s_mem_enabled) s_colour_ms+=wall_ms()-apply_start;
    precipitation(c,cx,cy,seconds);
}
