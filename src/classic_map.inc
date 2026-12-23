/* Original automap symbols from the user's game files. Cache frame numbers,
   not DT1 pointers, since explored zones can be unloaded. */
#define MAP_ART (1u<<29)
typedef struct {
    int type,orientation,style,first,last,frame[4],count,next;
} MapRule;
static MapRule *map_rules;
static int map_heads[4096], map_checked, map_types[36];
static Sprite map_sheet[2];

static unsigned map_bucket(int t,int o,int style)
{
    return (t*397u+o*83u+style*17u)&4095u;
}

static void classic_map_init(void)
{
    if(map_checked)return;
    map_checked=1;
    size_t n;
    uint8_t *d=fs_read("data/global/excel/automap.txt",&n);
    TxtTable table={0};
    int ok=d && !txt_load(d,n,&table);
    free(d);
    if(!ok)return;
    static const char *types[]={"","1 Town","1 Wilderness","1 Cave","1 Crypt",
        "1 Monestary","1 Courtyard","1 Barracks","1 Jail","1 Cathedral","1 Catacombs",
        "1 Tristram","2 Town","2 Sewer","2 Harem","2 Basement","2 Desert","2 Tomb",
        "2 Lair","2 Arcane","3 Town","3 Jungle","3 Kurast","3 Spider","3 Dungeon",
        "3 Sewer","4 Town","4 Mesa","4 Lava","5 Town","5 Siege","5 Barricade",
        "5 Temple","5 Ice","5 Baal","5 Lava"};
    static const char *orient[]={"fl","wl","wr","wtlr","wtll","wle","wre","wtr",
        "wld","wrd","","","co","","tr","","wbl","wbr"};
    for(int k=0;k<2;k++){
        d=fs_read(k?"data/global/ui/automap/maximaps.dc6":"data/global/ui/automap/maximap.dc6",&n);
        if(d && dc6_load(d,n,&map_sheet[k]))map_sheet[k]=(Sprite){0};
        free(d);
    }
    if(!map_sheet[0].frames){txt_free(&table);return;}
    map_rules=calloc(table.rows+1,sizeof *map_rules);
    if(!map_rules){txt_free(&table);return;}
    for(int i=table.rows-1;i>=0;i--){
        MapRule *r=&map_rules[i+1];
        const char *level=txt_get(&table,i,0), *tile=txt_get(&table,i,1);
        for(int k=1;k<36;k++)if(!strcmp(level,types[k]))r->type=k;
        if(!r->type || !*tile)continue;
        r->orientation=-1;
        for(int k=0;k<18;k++)if(!strcmp(tile,orient[k]))r->orientation=k;
        if(r->orientation<0)continue;
        r->style=atoi(txt_get(&table,i,2));
        r->first=atoi(txt_get(&table,i,3));
        r->last=atoi(txt_get(&table,i,4));
        for(int k=6;k<=12;k+=2){
            const char *v=txt_get(&table,i,k);
            int f=atoi(v);
            if(*v && f>=0 && f<map_sheet[0].frames_per_dir)r->frame[r->count++]=f;
        }
        if(!r->count)continue;
        unsigned b=map_bucket(r->type,r->orientation,r->style);
        r->next=map_heads[b];map_heads[b]=i+1;
        map_types[r->type]=1;
    }
    txt_free(&table);
}

static int classic_cell(int type,const Dt1Tile *tile,int x,int y)
{
    if(!tile)return 0;
    int o=tile->orientation,style=tile->main_index,seq=tile->sub_index;
    for(int k=map_heads[map_bucket(type,o,style)];k;k=map_rules[k].next){
        const MapRule *r=&map_rules[k];
        if(type!=r->type || o!=r->orientation || style!=r->style ||
           seq<r->first || (r->last>=0 && seq>r->last))continue;
        return 1+r->frame[((unsigned)x*73856093u ^ (unsigned)y*19349663u)%r->count];
    }
    return 0;
}

static uint32_t classic_tile(int tx,int ty)
{
    const Level *lv=world_level_at((tx+.5f)*TILE_SUB,(ty+.5f)*TILE_SUB);
    int t=lv?lv->map_type:0;
    if(t<=0 || t>=36 || !map_types[t])return 0;
    int a=0,b=0;
    for(int i=0;i<MAP_FLOORS;i++){
        int f=classic_cell(t,map_floor(&s_map,i,tx,ty),tx,ty);
        if(f)a=f;
    }
    for(int i=0;i<MAP_WALLS;i++){
        int f=classic_cell(t,map_wall(&s_map,i,tx,ty),tx,ty);
        int e=classic_cell(t,map_wall_extra(&s_map,i,tx,ty),tx,ty);
        if(f)b=f;
        if(e){if(!b)b=e;else a=e;}
    }
    return AUTOMAP_SEEN|MAP_ART|(unsigned)a|((unsigned)b<<11);
}
