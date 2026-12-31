"""mac_check.py ROMS [GAME ...] [--app GunRun.app] [--keep]: do 1, 2, 2 Turbo, X, 3, 4 and 5 run on this Mac as they do on Windows? The same silent runs as the Linux package's check.sh, without
sound and without a window, about a minute a game. ROMS: the folder with the ROM sets (mslug.zip, mslug3.zip, neogeo.zip ...), only read. What must come out is in slug-private/check.
Everything goes to slug-private/out/mac/test (deleted again when all is the same, unless --keep).
The pictures the Windows version made are in slug-private/check/windows (mslug-1400.png is 1400.png of mslug), to look at when something differs. No player's save or setting is touched."""
import argparse,hashlib,os,shlex,shutil,subprocess,sys
from pathlib import Path
a=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter);a.add_argument('roms');a.add_argument('games',nargs='*');a.add_argument('--app');a.add_argument('--keep',action='store_true');a=a.parse_intermixed_args()
P=Path(os.environ.get('SLUG_PRIVATE',Path(__file__).resolve().parents[2]/'slug-private')).resolve();K=P/'check';T=P/'out/mac/test';ROMS=Path(a.roms).resolve();R=(Path(a.app).resolve() if a.app else P/'out/mac/GunRun.app')/'Contents/Resources'
QUIET=dict(SDL_AUDIODRIVER='dummy',SDL_AUDIO_DRIVER='dummy',SDL_VIDEODRIVER='dummy',SDL_VIDEO_DRIVER='dummy',SLUG_QUIET='1');text=lambda n:shlex.split((K/n).read_text())
def run(d,log,seconds,args,**env):
    e={k:v for k,v in os.environ.items() if not k.startswith(('SLUG_','MSLUG_','NEOGE'))};e.update(QUIET,**env)
    with open(d/log,'wb') as f:
        try:c=subprocess.run([str(x) for x in args],cwd=d,env=e,stdout=f,stderr=subprocess.STDOUT,timeout=seconds).returncode
        except subprocess.TimeoutExpired:c='too slow, or it hung'
    return [] if c==0 else [f'{log}: ended with {c}: '+((d/log).read_text('utf8','replace').strip().split('\n')[-1])[:200]]
def old(n,d):
    (d/'settings.ini').write_text('[features]\npreset = custom\n');p=[R/('mslug2' if n=='mslug2t' else n),'--rom',ROMS/f'{n}.zip','--folder',d,*(('--version','turbo') if n=='mslug2t' else ())];e=dict(MSLUG_EXTENDED='1',MSLUG_OPTIMIZED='1');r=text('run12.txt')
    why=run(d,'log.txt',300,[*p,*r,'--input',K/'keys12.txt','--wav',d/'sound.wav',*(x for f in(1400,1900,2400) for x in('--screenshot',f'{f}:{d/str(f)}.png'))],**e)
    i=r.index('--frames');r[i+1]='600';why+=run(d,'log2.txt',150,[*p,'--load','1',*r,'--input',K/'keys12b.txt','--wav',d/'loaded.wav'],**e)
    for l in (K/f'{n}.sums').read_text().splitlines():
        h,x=l.split();f=sorted(d.rglob(x))
        if not f:why.append('no '+x)
        elif hashlib.sha256(f[0].read_bytes()).hexdigest()!=h:why.append(x+' differs')
    return why
def new(n,d):
    (d/'settings.ini').write_text('[features]\npreset = custom\nrun_ahead = off\n')
    why=run(d,'log.txt',300,[program(n),'--roms',ROMS/f'{n}.zip','--settings','settings.ini','--saves','.',*text('run.txt'),'--state-log','states.txt','--picture-log','pictures.txt','--shot','2400:2400.png'],NEOGECOMP_HIDDEN_WINDOW='1',MSLUG_DIPS='1 4 3 1 60 0',NEOGEOMP_WIDTH='400',NEOGEOMP_EXTENDED='1',NEOGEOMP_CACHE='0')
    for x in('states','pictures'):
        w=(K/f'{n}.{x}').read_text().splitlines();f=d/f'{x}.txt';h=f.read_text().splitlines() if f.exists() else []
        if h!=w:why.append(f'{x}: {len(h)} of {len(w)} there, the first that differs is '+str(next((i+1 for i,(p,q) in enumerate(zip(h,w)) if p!=q),min(len(h),len(w))+1)))
    return why
def program(n): # (in an app of its own, tools/mac_app.py)
    t=R/f'engine/{n}.app/Contents/MacOS/{n}';return t if t.exists() else R/'engine'/n
bad=0
for n in a.games or 'mslug mslug2 mslug2t mslugx mslug3 mslug4 mslug5'.split():
    if not program(n).exists():print(n+': not in the app');continue
    if not (ROMS/f'{n}.zip').exists():print(f'{n}: not checked, no {n}.zip');continue
    d=T/n
    if d.exists():shutil.rmtree(d)
    d.mkdir(parents=True);why=(new if n[-1] in'345' else old)(n,d);bad+=bool(why);print(n+': '+('; '.join(why) if why else 'the same as on Windows'),flush=True)
    if not why and not a.keep:shutil.rmtree(d)
sys.exit(bool(bad))
