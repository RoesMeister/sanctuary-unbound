/* Only compiled into the local benchmark build. Keep sessions across launcher restarts. */
typedef struct {
    int profile, act, level, local, players, views, demo, recording;
} FxScene;
typedef struct {
    FxScene scene;
    double ms, draw, present, logic, worst, night, storm, units;
    unsigned frames, ticks, slow33, slow50, snow, flashes, hist[251];
} FxSample;

static void fx_write(const FxSample *s)
{
    static long long session;
    static int warned;
    if (!s->frames) return;
    FILE *f = fopen("atmosphere.csv","ab+");
    if (!f) {
        if (!warned++) perror("atmosphere.csv");
        return;
    }
    if (!session) session = (long long)time(NULL);
    if (!fseek(f,0,SEEK_END) && ftell(f)==0)
        fprintf(f,"session,uptime_ms,mode,act,level,local,players,views,demo,recording,units,night,storm,snow_frames,flash_frames,frames,elapsed_ms,fps,draw_ms,present_ms,logic_ms,ticks,p95_ms_cap250,max_ms,over33,over50,rss_kib,peak_kib,available_kib,map_bytes,gfx_bytes,audio_bytes,light_bytes\n");
    long rss,peak,avail;
    compat_memory_kib(&rss,&peak,&avail);
    unsigned p95=0,count=0;
    while (p95<250 && (count+=s->hist[p95])*100 < s->frames*95) ++p95;
    const char *names[]={"Performance","Classic","Enhanced"};
    FxScene c=s->scene;
    double n=s->frames;
    fprintf(f,"%lld,%u,%s,%d,%d,%d,%d,%d,%d,%d,%.1f,%.3f,%.3f,%u,%u,%u,%.2f,%.2f,%.3f,%.3f,%.3f,%u,%u,%.2f,%u,%u,%ld,%ld,%ld,%zu,%zu,%zu,%zu\n",
            session,SDL_GetTicks(),names[c.profile],c.act,c.level,c.local,c.players,c.views,c.demo,c.recording,
            s->units/n,s->night/n,s->storm/n,s->snow,s->flashes,s->frames,s->ms,1000*n/s->ms,
            s->draw/n,s->present/n,s->ticks?s->logic/s->ticks:0,s->ticks,p95,s->worst,s->slow33,s->slow50,
            rss,peak,avail,(size_t)map_memory(&s_map),(size_t)units_gfx_bytes(),
            (size_t)audio_memory(),(size_t)video_light_bytes());
    if (fclose(f) && !warned++) perror("atmosphere.csv");
}

void game_fx_sample(int active,double ms,double draw,double present,double logic,int ticks)
{
    static FxSample s;
    static int ready;
    active = active && s_num_local>0 && !s_main_pause.paused && s_join_pending<0;
    for (int k=0; active && k<s_num_local; ++k) {
        const Player *p=&s_pl[s_local[k]];
        active=!s_local_pause[k].paused && !p->inv_open && !p->wp_open && p->dialog_npc<0;
    }
    const Level *lv=active?s_pl[s_local[0]].level:NULL;
    int views=1;
    if (active && s_num_local>1 && s_split.root.progress>0)
        views=2+(s_split.side[0].progress>0)+(s_split.side[1].progress>0);
    FxScene c={s_atmosphere,s_act,lv?lv->id:0,s_num_local,s_num_players,views,s_demo,
               active && video_record_status()==RECORD_ACTIVE};
    if (!lv || !ready || memcmp(&c,&s.scene,sizeof c)) {
        fx_write(&s);
        s=(FxSample){.scene=c};
        ready=lv!=NULL;
        return; /* Skip the transition frame, including time spent loading. */
    }
    if (ms<=0) return;
    Climate w=climate_at(lv);
    s.frames++; s.ticks+=ticks; s.ms+=ms; s.draw+=draw; s.present+=present; s.logic+=logic;
    s.units+=units_count(); s.night+=w.night; s.storm+=w.storm;
    s.snow+=w.snow && w.storm>0; s.flashes+=w.flash>0;
    s.hist[ms>=250?250:(int)ceil(ms)]++;
    s.slow33+=ms>1000./30; s.slow50+=ms>50;
    if (ms>s.worst) s.worst=ms;
    if (s.ms>=5000) {
        fx_write(&s);
        s=(FxSample){.scene=c};
    }
}
