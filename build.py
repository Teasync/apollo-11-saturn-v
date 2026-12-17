#!/usr/bin/env python3
"""Build the portable Apollo 11 player. Requires clang++ and wasm-ld (or rust-lld)."""
import argparse, base64, json, os, shutil, subprocess, tempfile
from pathlib import Path

root=Path(__file__).resolve().parent
os.chdir(root)
parser=argparse.ArgumentParser()
parser.add_argument('--pack',action='store_true',help='reuse the last engine binary')
parser.add_argument('--output',type=Path,default=Path('index.html'),help='destination for the offline player')
parser.add_argument('--full-pad',type=Path,metavar='CACHE',help='use the 320×180×488 launch cache built with -DFULL_PAD')
args=parser.parse_args()
engine=Path('engine.full.wasm' if args.full_pad else 'engine.wasm')
flags=['-DFULL_PAD'] if args.full_pad else []

def output(*cmd):
    return subprocess.check_output(cmd,text=True).strip()

def linker():
    wasm=os.environ.get('WASM_LD') or shutil.which('wasm-ld')
    if wasm:return [wasm]
    if shutil.which('rustc'):
        sysroot=Path(output('rustc','--print','sysroot'))
        host=next(s[6:] for s in output('rustc','-vV').splitlines() if s.startswith('host: '))
        lld=sysroot/'lib'/'rustlib'/host/'bin'/'rust-lld'
        if lld.exists():return [str(lld),'-flavor','wasm']
    raise SystemExit('Install LLVM with wasm-ld or set WASM_LD to its path.')

def compile_engine(cpp='engine/engine.cpp',dest=engine,options=flags):
    with tempfile.TemporaryDirectory() as tmp:
        obj=str(Path(tmp)/'engine.o')
        subprocess.run([os.getenv('CXX','clang++'),'--target=wasm32-unknown-unknown','-std=c++20',
            *options,'-O3','-mbulk-memory','-ffreestanding','-fno-exceptions','-fno-rtti','-Wall',
            '-Wextra','-Wno-unused-parameter','-fno-threadsafe-statics','-c',cpp,'-o',obj],check=True)
        subprocess.run(linker()+[obj,'--no-entry','--export=__wasm_call_ctors','--export-memory','--strip-all','--allow-undefined',
            '-z','stack-size=1048576','-o',str(dest)],check=True)

def data(p):return base64.b64encode(p.read_bytes()).decode('ascii')
def pack():
    if not Path('web/shell.html').is_file():return
    text=Path('web/shell.html').read_text()
    assets={p.stem:'data:image/'+('webp' if p.suffix=='.webp' else 'jpeg')+';base64,'+data(p)
            for p in sorted(Path('assets').iterdir()) if p.suffix in ('.jpg','.webp') and p.stem not in ('cape','storm','cloud')}
    shaders={p.name:p.read_text() for p in sorted(Path('shaders').glob('*.glsl'))}
    shaders['object.frag.glsl']=shaders['object.frag.glsl'].replace(
        '#include "mirror.glsl"',shaders.pop('mirror.glsl'))
    waves=shaders.pop('waves.glsl')
    for name in ('sky.frag.glsl','compose.frag.glsl'):
        shaders[name]=shaders[name].replace('#include "waves.glsl"',waves)
    weather=shaders.pop('weather.glsl')
    for name in ('object.frag.glsl','sky.frag.glsl'):
        shaders[name]=shaders[name].replace('#include "weather.glsl"',weather)
    css=Path('web/player.css').read_text()
    for font in Path('assets').glob('*.woff2'):
        css=css.replace('@'+font.name+'@','data:font/woff2;base64,'+data(font))
    js='\n'.join(p.read_text() for p in sorted(Path('web').glob('*.js')))
    html=(text.replace('/*STYLE*/',css)
        .replace('/*SHADERS*/',json.dumps(shaders))
        .replace('/*ASSETS*/',json.dumps(assets))
        .replace('/*CLOUDS*/',json.dumps(data(Path('assets/clouds.gz'))))
        .replace('/*ATMOSPHERE*/',json.dumps(data(Path('assets/atmosphere.vol'))))
        .replace('/*TURBULENCE*/',json.dumps(data(Path('assets/eddies.vol'))))
        .replace('/*FOIL*/',json.dumps(data(Path('assets/insulation.vol'))))
        .replace('/*SONIC*/',json.dumps(data(Path('assets/sonic.gz'))))
        .replace('/*SHEAR*/',json.dumps(data(Path('assets/shear.gz'))))
        .replace('/*SHORES*/',json.dumps(data(Path('assets/wetlands.gz'))))
        .replace('/*SHROUD*/',json.dumps(data(Path('assets/shroud.gz'))))
        .replace('/*CHAMBERS*/',json.dumps(data(Path('assets/stream.gz'))))
        .replace('/*CRYOGENIC*/',json.dumps(data(Path('assets/vents.gz'))))
        .replace('/*LIGHTOFF*/',json.dumps(data(Path('assets/start.gz'))))
        .replace('/*DELUGE*/',json.dumps(data(args.full_pad or Path('assets/pad.gz'))))
        .replace('/*COUNTDOWN*/',json.dumps(data(Path('assets/countdown.mp3'))))
        .replace('/*ENGINE*/',json.dumps(data(engine)))
        .replace('/*SCRIPT*/',js))
    # Replace a previous standalone build only after the complete bundle
    # has landed, so a browser reload never sees a partially written page.
    with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',dir=args.output.parent,delete=False) as tmp:
        tmp.write(html)
    Path(tmp.name).chmod(0o644)
    os.replace(tmp.name,args.output)
    print(f'{args.output} {len(html.encode())/1e6:.2f} MB, self contained')
if not args.pack:
    compile_engine()
    if not args.full_pad:
        compile_engine('engine/smoke-worker.cpp',Path('smoke-worker.wasm'),[])
pack()
