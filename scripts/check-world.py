"""Run in a disposable Windows build directory with src/, windows.rsp and SDL2.dll.
Usage: python check-world.py PATH_TO_ZIG PATH_TO_DATA_ZIP
The test-only executable has separate input and save directories.
"""
import sys
import os,subprocess,tempfile,shutil,re
from pathlib import Path

root=Path.cwd()

zig, archive = sys.argv[1:]
src=Path('src/game.c').read_bytes()
hook=r"""
        if (getenv("ROUTE") && s_ticks==2) {
            float x=0,y=0,a=0,b=0;
            if (s_act==1) {
                zone_load(world_level_zone(2));
                zone_load(world_level_zone(3));
                int fire=units_find("RogueBonfire",&x,&y),wp=units_find("WaypointOutsideAct1",&a,&b);
                a=b=0;
                int points[8],np=units_find_all("WaypointOutsideAct1",points,8);
                wp=-1;
                for(int l=0;l<np;l++) if (units_zone(points[l])==world_level_zone(3)) { units_position(points[l],1,&a,&b); wp=0;break; }
                int distance=fire||wp?-2:path_length(x,y+5,a,b);
                fprintf(stderr,"ROUTE seed=%u fire=%d wp=%d distance=%d start=%.1f,%.1f end=%.1f,%.1f\n",s_world_seed,fire,wp,distance,x,y,a,b);
            }
            if (getenv("MAZES")) {
                int ids[]={18,19,21,22,23,24,100,101};
                for(int l=0;l<8;l++) {
                    if ((ids[l]<100)!=(s_act==1)) continue;
                    int rect[64][4],z=world_level_zone(ids[l]);
                    if(z<0)continue;
                    zone_load(z);
                    int n=world_zone_rooms(z,rect,64);
                    fprintf(stderr,"ROOM diff=%d id=%d count=%d\n",s_diff,ids[l],n);
                }
            }
        }
        if (getenv("CITY") && s_ticks==2) {
            int z=world_level_zone((int[]){0,1,40,75,103,109}[s_act]),xx,yy,xe,ye;
            world_zone_rect(z,&xx,&yy,&xe,&ye);
            int dx=0,dy=0;
            sscanf(getenv("CITY"),"%d,%d",&dx,&dy);
            float x=(xx+dx)*5+2.5f,y=(yy+dy)*5+2.5f;
            if (s_act==1 && dx==28) { x=(xx+28)*5-.5f; y=(yy+20)*5-1.5f; }
            find_free_spot(&x,&y);
            fprintf(stderr,"CITY %d %d %d pos %.1f %.1f rel %.1f %.1f\n",s_act,xx,yy,x,y,x/5-xx,y/5-yy);
            place_at(&s_pl[0],0,x,y);
        }
        if (getenv("PEAK") && s_ticks==2) {
            int z=world_level_zone(120),xx,yy,xe,ye;
            zone_load(z);
            world_zone_rect(z,&xx,&yy,&xe,&ye);
            float x=(xx+15)*5+.5f,y=(yy+18)*5+.5f;
            find_free_spot(&x,&y);
            place_at(&s_pl[0],0,x,y);
        }
        if (getenv("THAW")) {
            static int k;
            if (++k==3) {
                int z=world_level_zone(114),id;
                zone_load(z);
                if (units_find_all("AnyaYetAgain",&id,1)==1) {
                    float x,y;
                    units_position(id,1,&x,&y);
                    place_at(&s_pl[0],0,x+2.5f,y);
                    s_pl[0].anya_q=3;
                    give_quest_item(&s_pl[0],"ice");
                    a5_interact(&s_pl[0],"AnyaYetAgain",id,x,y);
                    fprintf(stderr,"TEST use=%d %f,%f to %f,%f\n",s_pl[0].anya_q,x,y,s_thaw.x,s_thaw.y);
                } else fprintf(stderr,"TEST missing ice\n");
            }
            if (k%10==0) {
                float a=0,b=0;int id;
                if (s_thaw.timeout>0) units_position(s_thaw.actor,1,&a,&b);
                fprintf(stderr,"TEST %d Anya=%.2f,%.2f wait=%d walk=%d town=%d\n",k,a,b,s_thaw.wait,s_thaw.timeout,units_find_all("drehya",&id,1)?units_zone(id):-1);
            }
        }
        if (getenv("HALLPAIR") && s_num_players==2 && s_ticks==2) {
            place_at(&s_pl[0],0,2917,217);place_at(&s_pl[1],1,2958,255);
        }
"""
fade_test=b"""
        if (getenv("HALLPAIR") && s_num_local==1 && s_num_players==2) {
            HallFade probe={0};
            int closed=hall_fade_step(&probe,1,100,1,0);
            int first=hall_fade_step(&probe,2,200,1,1);
            int second=hall_fade_step(&probe,3,300,1,1);
            int reverse=hall_fade_step(&probe,4,400,1,0);
            int end=hall_fade_step(&probe,5,500,1,0);
            int open=0;
            for (int j=1;j<=5;j++) open=hall_fade_step(&probe,5+j,500+100*j,1,1);
            if (closed==0 && first>0 && second>first && reverse==first && end==0 && open==32)
                fprintf(stderr,"PASS hall reversal and full fade\\n");
            fprintf(stderr,"HALLSTEP %d %d\\n",hall_occupied,hall_step);
        }
"""
needle=b'        if (getenv("D2_HALL_TRACE")) fprintf(stderr,"hall origin='
assert src.count(needle)==1
src=src.replace(needle,fade_test+needle)
room=b'    town_rooms(m,rooms);'
assert src.count(room)==1
src=src.replace(room,room+br"""
    if (getenv("CITY"))
        fprintf(stderr,"ROOMSTATE %d %d\n",rooms[0].step,rooms[1].step);
""")
Path('src/rescue-fixture.c').write_bytes(src.replace(b'        quest_tick();',hook.encode()+b'        quest_tick();'))
Path('rescue.rsp').write_bytes(Path('windows.rsp').read_bytes().replace(b'src/game.c',b'src/rescue-fixture.c').replace(b'Diablo II Reimagined.exe',b'probe.exe'))
subprocess.run([zig,"cc","@rescue.rsp","-s"],check=True)
with tempfile.TemporaryDirectory(dir=root) as tmp:
 p=Path(tmp)
 shutil.copyfile(archive,p/'data.zip')
 shutil.copyfile('SDL2.dll',p/'SDL2.dll')
 shutil.copyfile('probe.exe',p/'game.exe')
 def run(name,mode,weather,act=1,pos='',players=1,frames=45):
  save=p/name
  save.mkdir()
  (save/'opciones.txt').write_text(f'atmosphere {mode}\n')
  env=dict(os.environ,D2_SAVE_DIR=str(save),D2_ACT=str(act),D2_SEED='601',D2_WEATHER_PREVIEW=str(weather),D2_ATMOSPHERE=str(mode),D2_START=pos,D2_MEM_LOG='1',D2_BENCH_PARTS='1')
  if name.startswith('anya'):env.update(THAW='1',D2_GOD='1')
  elif name.startswith("path"):
   env.update(ROUTE="1",D2_SEED=name[4:],D2_DIFF=str(mode))
   if int(name[4:])<604:env.update(MAZES="1")
  elif name.startswith("new"):env.update(CITY=pos,D2_START="")
  elif name.startswith("summit"):env.update(PEAK="1",D2_GOD="1")
  else:env.update(HALLPAIR='1',D2_HALL_TRACE='1')
  r=subprocess.run([p/'game.exe','--headless','--players',str(players),'--frames',str(frames),'--screenshot',name+'.bmp'],cwd=p,env=env,capture_output=True,timeout=45)
  log=(r.stdout+r.stderr).decode(errors='replace')
  (root/(name+'.log')).write_text(log,encoding='utf8')
  r.check_returncode()

  shutil.copyfile(p/(name+'.bmp'),root/(name+'.bmp'))
  return log

 for seed in range(600,616):
  log=run('path'+str(seed),seed%3,1,frames=6)
  assert re.search(r'fire=0 wp=0 distance=[1-9]',log), log[-900:]
  if seed<603:
   expected=[[12,12,6,6,6,6],[24,24,12,12,12,12],[36,36,24,20,16,12]][seed%3]
   assert [int(x) for x in re.findall(r'ROOM .*?count=(\d+)',log)]==expected, log[-900:]
  print('PASS camp',seed,flush=True)
 for seed in range(600,603):
  log=run('path0'+str(seed),seed%3,1,3,frames=6)
  counts=[int(x) for x in re.findall(r'ROOM .*?count=(\d+)',log)]
  assert len(counts)==2 and counts[0]>=10 and counts[1]>=12 and (seed==600 or counts==[16,48]),counts
  print('PASS Durance',seed,counts,flush=True)
 log=run('pair',2,3,5,'2917,217',2,90)
 assert 'PASS hall reversal and full fade' in log
 assert 'HALLSTEP 1 32' in log and 'HALLSTEP 0 0' in log
 assert all('marked=1 inside='+v in log for v in ['0','1'])
 log=run('anya-end',2,1,5,frames=240)
 assert 'TEST use=4' in log and 'walk=-' in log and 'walk=0 town=0' in log
 run('anya',2,1,5,frames=32)
 log=run('summit-edge',2,1,5,frames=46)
 assert 'k9trlitwlhth.dcc' not in log.lower(),log[-900:]
 for act,x,y,state in [(2,27,6,'32 0'),(2,11,29,'0 32'),(2,16,34,'0 0'),
                       (3,16,2,'32 0'),(3,8,19,'0 32'),(4,5,7,'32 0'),
                       (1,30,9,'0 0'),(1,32,8,'0 0'),(1,28,20,'0 24')]:
  log=run(f'new{act}-{x}',2,1,act,f'{x},{y}')
  assert 'CITY ' in log and 'ROOMSTATE ' in log
  assert 'ROOMSTATE '+state in log, log[-900:]
  print('PASS town',act,x,y,flush=True)
 print('PASS hall, Anya and Summit capture')
