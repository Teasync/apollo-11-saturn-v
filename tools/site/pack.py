#!/usr/bin/env python3
"""Package the portable C++ engine and web player for static hosting.

Build engine.wasm with build.py and the plates with poster.cjs. Requires
Node with sharp on NODE_PATH. All network resources are same-origin. Only
the two screen-dependent terrain resolutions differ in the manifests.
"""
from pathlib import Path
import argparse
import base64
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile

TOOLS=Path(__file__).resolve().parent
ROOT=TOOLS.parents[1]
ASSETS=ROOT/'assets'
WEB=ROOT/'web'
SHADERS=ROOT/'shaders'
SITE=ROOT/'sites/apollo-11'
SOURCE={
    'binary':ROOT/'engine.wasm','countdown':ASSETS/'countdown.mp3',
    'eddies':ASSETS/'eddies.vol','insulation':ASSETS/'insulation.vol',
    'atmosphereLut':ASSETS/'atmosphere.vol','lightoff':ASSETS/'start.gz',
    'deluge':ASSETS/'pad.gz','weatherData':ASSETS/'clouds.gz',
    'cryogenic':ASSETS/'vents.gz','expansion':ASSETS/'sonic.gz',
    'mixing':ASSETS/'shear.gz','chambers':ASSETS/'stream.gz',
    'outerLayer':ASSETS/'shroud.gz','drainage':ASSETS/'wetlands.gz'
}


def modify(text,before,after):
    if text.count(before)!=1:raise ValueError('Expected one '+before)
    return text.replace(before,after)


def media(dest,cache):
    subprocess.run(['node',TOOLS/'maps.cjs',ASSETS,cache],check=True)
    files={k:{} for k in ['shared','touch','desktop']}
    def add(group,key,p,meta=None):
        blob=p.read_bytes()
        sha=hashlib.sha256(blob).hexdigest()
        name=f'flight/{key}-{sha[:16]}.bin'
        spec={'url':name,'bytes':len(blob),'hash':sha}
        if meta:spec.update(meta)
        if p.suffix in ['.jpg','.webp']:
            spec['mime']='image/jpeg' if p.suffix=='.jpg' else 'image/webp'
        files[group][key]=spec
        (dest/name).write_bytes(blob)
    from series import SERIES,partition,weather,fixed_asset
    for key,p in SOURCE.items():
        if key in SERIES:
            for k,block,meta in partition(p,key,cache):
                add('shared',k,block,meta)
        elif key=='weatherData':
            for k,block in weather(p,cache):
                add('shared',k,block)
        elif p.suffix in ('.wasm','.vol'):
            block,meta=fixed_asset(p,cache)
            add('shared',key,block,meta)
        else:add('shared',key,p)
    for p in sorted(ASSETS.iterdir()):
        if p.suffix not in ('.jpg','.webp') or p.stem in ('cape','storm','cloud'):continue
        cap=cache/p.name
        if cap.is_file():
            add('touch',p.stem,cap)
            add('desktop',p.stem,p)
        else:add('shared',p.stem,p)
    for key in ['touch','desktop']:
        sizes=[entry['bytes'] for bank in ['shared',key] for entry in files[bank].values()]
        print(key,len(sizes),'requests',round(sum(sizes)*1e-6,2),'MB')
    for img in ('portrait1080','portrait1920','portrait2880','landscape1080','landscape1800','square1440'):
        shutil.copyfile(cache/(img+'.webp'),dest/'art'/(img+'.webp'))
    for kind in ['*.woff2','*-OFL.txt']:
        for font in ASSETS.glob(kind):shutil.copyfile(font,dest/'art'/font.name)
    return files


def worker(dest):
    # File-backed worker for sites that disallow blob scripts. The helper
    # runs only while a touch device is traversing the launch interval.
    module=base64.b64encode((ROOT/'smoke-worker.wasm').read_bytes()).decode()
    code=modify((TOOLS/'smoke-worker.js').read_text(),'/*SOLVER*/',module)
    name='steam-'+hashlib.sha256(code.encode()).hexdigest()[:16]+'.js'
    (dest/name).write_text(code)
    subprocess.run(['node','--check',dest/name],check=True)
    return name


def program(files,worker_name):
    source={p.name:p.read_text() for p in sorted(SHADERS.glob('*.glsl'))}
    source.update({p.name:p.read_text() for p in TOOLS.glob('parcel*.glsl')})
    # The full and adaptive fields use the same positions along the plume.
    # Sample cell centers at both ends of either discretization.
    source['medium.frag.glsl']=source['medium.frag.glsl'].replace('(.5+95.*x)/96.',
        '((.5+(float(textureSize(carrierMap,0).z)-1.)*x)/float(textureSize(carrierMap,0).z))')
    source['object.frag.glsl']=modify(source['object.frag.glsl'],'#include "mirror.glsl"',source.pop('mirror.glsl'))
    waves=source.pop('waves.glsl')
    for name in ('sky.frag.glsl','compose.frag.glsl'):
        source[name]=modify(source[name],'#include "waves.glsl"',waves)
    weather=source.pop('weather.glsl')
    for name in ('object.frag.glsl','sky.frag.glsl'):
        source[name]=modify(source[name],'#include "weather.glsl"',weather)
        # Explicit LODs in the flight renderer are expressed in texels of
        # the original atlas. Preserve each pixel's physical footprint when
        # substituting the smaller phone atlas, including reflected rays.
        maps=[('earth','uv','lod',8192)] if name.startswith('object') else [
            ('earth','map','lod',8192),
            ('region','florida','max(0.,log2(footprint*2.45))',2304),
            ('lagoon','coastal','max(0.,log2(footprint*27.))',3072),
            ('county','cape','localLOD',4000),
            ('district','site','max(.0,log2(pixel*.969))',3584),
            ('night','map','max(0.,log2(footprint/8.69))',4608),
        ]
        for field,uv,lod,width in maps:
            tex=field+'Map'
            bias=f'log2(float(textureSize({tex},0).x)/{width}.)'
            source[name]=modify(source[name],f'textureLod({tex},{uv},{lod})',
                                f'textureLod({tex},{uv},max(0.,{lod}+{bias}))')
    # Extract the loader promises so the static tables can be released
    # after texture upload and recreated after a WebGL context restoration.
    parts={p.stem:p.read_text() for p in sorted(WEB.glob('*.js'))}
    tables=parts['00-simulation']
    tables=tables[tables.index('async function inflate('):]
    init=[]
    clear=[]
    def defer(m):
        name,value=m.groups()
        if value.startswith('unpackSeries') or name in ('exhaustFlow','annulus','turbulentShear','sonicField','weatherMaps'):return ''
        init.append(name+'='+value+';')
        clear.append(name+'=null;')
        return 'let '+name+';'
    parts['00-simulation']=re.sub(r'^const (\w+)=((?:inflate|unpackSeries)\(.*);$',defer,tables,flags=re.M)
    assert len(init)==1 and len(clear)==1
    # Apply the offline planar decoder to one hour of cloud or wind at a time.
    tables=parts['00-simulation']
    tables=modify(tables,'function cloudTiles(data){','function cloudTiles(data,sky,wind){')
    parts['00-simulation']=modify(tables,
        'unpack(1440,721,6,false),unpack(720,361,2,true)',
        'unpack(1440,721,sky,false),unpack(720,361,wind,true)')
    net=(TOOLS/'network.js').read_text()
    net=modify(net,'/*TRANSFER*/',(TOOLS/'transfer.js').read_text())
    net=modify(net,'/*NETWORK*/',json.dumps(files,separators=(',',':')))
    net=modify(net,'/*INFLATE*/','\n    '.join(init))
    net=modify(net,'/*RELEASE*/','\n    '.join(clear))
    device=parts['02-device']
    device=modify(device,"        this.makeProgram('medium','medium.frag');",
        "        this.makeProgram('medium','medium.frag');\n        ParcelField.setup(this);\n        StageField.setup(this);\n        WaveField.setup(this);")
    device=modify(device,'&&this.lastFanTime!==this.ctrl[0]','&&!this.air.flightMaps.raster&&this.lastFanTime!==this.ctrl[0]')
    a=device.index("                if(!this.tex.stagingMap)")
    b=device.index("            }\n            g.enable(g.BLEND);",a)
    assert 'this.e.stagingField()' in device[a:b]
    device=device[:a]+'                StageField.update(this);\n'+device[b:]
    a=device.index('const images=Promise.all(')
    b=device.index("this.makeProgram('depth'",a)
    device=device[:a]+'const images=textures(this);\n        '+device[b:]
    device=modify(device,"createStencils(this.limit)","createStencils(this.mobile?Math.min(2048,this.limit):this.limit)")
    # Keep full near-weather and plume resolution on handsets. The two
    # largest render targets are bounded separately to limit MSAA peaks.
    device=modify(device,"""        this.fluid=new FlowCache(this,await padSequence);
        this.vents=new VentCache(this,await ventSequence);
        this.startup=new StartCache(this,await startSequence);""","        this.air=new ActiveVolumes(this);")
    device=modify(device,'        const density=this.e.smokeVolume();','        StageField.trim(this,this.ctrl[0]);\n        this.air.current(this.ctrl[0]);\n        const density=this.e.smokeVolume();')
    # Allocate complete array textures once. Only transfer the layers
    # before the shader needs them, preserving all original mip levels.
    a=device.index('        const maps=await weatherMaps;')
    b=device.index("        this.image('stencils'",a)
    device=device[:a]+"""        for(const [name,w,h,d] of [['cloudMap',1440,721,6],['stormMap',720,361,2]]){
            const t=g.TEXTURE_2D_ARRAY,tex=this.tex[name]=g.createTexture();
            this.bind(name,tex,t);
            g.texStorage3D(t,1+Math.floor(Math.log2(w)),g.RGBA8,w,h,d);
            this.filtering(t,g.LINEAR_MIPMAP_LINEAR,g.REPEAT);
            g.texParameteri(t,g.TEXTURE_WRAP_T,g.CLAMP_TO_EDGE);
        }
"""+device[b:]
    # The desktop and phone paths use exactly the same table upload code
    # as the offline player. Only the time of the upload changes.
    device=modify(device,"        this.volume('carrierMap',112,112,96,null,false);",'')
    a=device.index('        // Two plume scales')
    b=device.index('        const sonic=this.tex.sonicMap',a)
    c=device.index('        this.target(null);',b)
    install=("    installExhaust(exhaustFlow,annulus,turbulentShear){\n        const g=this.g;\n"
             +device[a:b].replace('await ','')
             +"    }\n    installCondensation(sonicField){\n        const g=this.g;\n"
             +device[b:c].replace('await ','')+"    }\n")
    device=device[:a]+device[c:]
    install+="""
    installWeather(name,layers){
        const g=this.g,t=g.TEXTURE_2D_ARRAY;
        this.bind(name,this.tex[name],t);
        for(const [start,{w,h,d,out}] of layers)
            g.texSubImage3D(t,0,0,0,start,w,h,d,g.RGBA,g.UNSIGNED_BYTE,out);
        g.generateMipmap(t);
    }
"""
    device=modify(device,'    size(w,h){',install+'    size(w,h){')
    parts['02-device']=device
    # Touch devices start with an adaptive motion budget and high-quality
    # paused exposures. A manual quality choice stays in force.
    player=parts['06-player']
    parts['02-parcel']=(TOOLS/'parcel.js').read_text()
    parts['02-stage']=(TOOLS/'parcel-stage.js').read_text()
    parts['02-wave']=(TOOLS/'parcel-wave.js').read_text()
    parts['02-worker']=modify((TOOLS/'lookahead.js').read_text(),'/*WORKER*/',worker_name)
    player=modify(player,"const maxPixels=q==='cinema'?", "const maxPixels=this.gpu.mobile?(q==='cinema'?1792000:q==='high'?1350000:q==='fast'?690000:1060000):q==='cinema'?")
    player=modify(player,'            this.dragEvent=p.p;',"""            this.dragEvent=p.p;
            this.fine={x:e.clientX,t:p.t,origin:e.clientY,unlocked:false};""")
    player=modify(player,'            const track=locate(e);',"""            const track=locate(e);
            const suffix=this.scrubbing?precisionSeek(this,e,track):'';""")
    player=modify(player,"bubble.lastElementChild.textContent=formatTime(track.t,1);",
        "bubble.lastElementChild.textContent=formatTime(track.t,suffix?3:1)+suffix;")
    player=modify(player,"this.scrubbing=false;this.t0=performance.now();",
        "this.scrubbing=false;this.fine=null;this.t0=performance.now();")
    player=modify(player,'this.playing&&!this.scrubbing&&!document.hidden,this.state',
        'this.playing&&!this.awaitingAir&&!this.scrubbing&&!document.hidden,this.state')
    player=modify(player,'if(this.playing&&!this.scrubbing&&!document.hidden){',
        'if(this.playing&&!this.awaitingAir&&!this.scrubbing&&!document.hidden){')
    player=modify(player,'        this.cancelStill();\n        const c=this.c;',
        '        if(!enoughAir(this))return;\n        this.cancelStill();\n        const c=this.c;')
    player=modify(player,"        this.startStill();","        this.startStill();\n        finishPhoto(this);")
    parts['06-player']=player
    parts['07-input']=modify(parts['07-input'],'    transition(){','    transition(){\n        if(this.awaitingAir)return;')
    parts['08-menus']=modify(parts['08-menus'],"html=keys.map(","html=portable?touchGuide():keys.map(")
    parts['09-highlights']=modify(parts['09-highlights'],"        if(this.needsRender||!this.still)this.draw();",
        """        if(this.needsRender||!this.still)this.draw();
        if(this.awaitingAir)return queuePhoto(this);""")
    subprocess.run(['node',TOOLS/'shot-clock.cjs','--check'],check=True)
    residency=modify((TOOLS/'residency.js').read_text(),'/*MAPS*/',(TOOLS/'tables.js').read_text())
    parts['09-site']=(TOOLS/'controls.js').read_text()+'\n'+residency
    parts['09-meter']=(TOOLS/'meter.js').read_text()
    main=parts['10-main']
    main='function reportFailure(error){showFailure(error)}\n'+main[main.index('async function start('):]
    main=modify(main,'    engine.initialize();',"""    engine.initialize();
    updateLoad('Lighting the scene',.93,'Saturn V');
    await readFrame();""")
    main=modify(main,'    const player=new FlightPlayer(device);',"""    releaseTables();
    updateLoad('Focusing the camera',.98,'T−00:00:20');
    await readFrame();
    const player=new FlightPlayer(device);""")
    main=modify(main,"        $('loading').textContent='Graphics paused. Waiting for your GPU…';",
        """        $('hud').inert=true;
        updateLoad('Graphics paused',0,'Waiting for your GPU…');""")
    main=modify(main,'            const gpu=new Device(canvas,engine);',"""            await provision(true);
            if(generation!==restoring)return;
            const gpu=new Device(canvas,engine);""")
    main=modify(main,'            player.gpu=gpu;',"""            releaseTables();
            $('hud').inert=false;
            player.gpu=gpu;""")
    main=modify(main,'        player.still=null;','        player.still=null;player.gpu.padAhead?.stop();')
    main=modify(main,'    player.launch();',"""    enableFieldRetry(player);
    if(new URLSearchParams(location.search).has('meter'))attachMeter(player);
    if(document.documentElement.requestFullscreen)$('full').classList.add('supported');
    player.launch();
    $('hud').inert=false;""")
    main=modify(main,".98,'T−00:00:20'",".98,filmIndex===null?'T−00:00:20':formatTime(filmClock.view(filmIndex)[0],1)")
    main=modify(main,'start().catch(reportFailure);','enter().catch(reportFailure);')
    parts['10-main']=main
    constants='\n'.join(f"const {key}='{key}';" for key in SOURCE)
    return ("'use strict';\n(()=>{\nconst source="+json.dumps(source)+';\n'+constants+'\n'+
            net+'\n'+'\n'.join(parts[name] for name in sorted(parts))+'\n})();\n')


def pack(dest,cache,film,exterior=None):
    for sub in ['art','flight']:(dest/sub).mkdir(parents=True,exist_ok=True)
    files=media(dest,cache)
    script=program(files,worker(dest))
    (dest/'player.js').write_text(script)
    subprocess.run(['node','--check',dest/'player.js'],check=True)
    shell=(WEB/'shell.html').read_text()
    raw=(WEB/'player.css').read_text()
    for font in ASSETS.glob('*.woff2'):
        raw=modify(raw,'@'+font.name+'@','art/'+font.name)
    fonts,raw=raw.split(':root{',1)
    deck=modify((TOOLS/'flight-deck.css').read_text(),'/*FONTS*/',fonts.replace('font-weight:','font-display:swap;font-weight:'))
    (dest/'flight-deck.css').write_text(deck)
    (dest/'player.css').write_text(':root{'+raw+'\n'+(TOOLS/'touch.css').read_text())
    svg=shell[shell.index('<svg class="patch"'):shell.index('</svg>')+6]
    (dest/'mark.svg').write_text(svg.replace('<svg ','<svg xmlns="http://www.w3.org/2000/svg" color="#fff" ').replace(
        '<circle cx="28" cy="28"','<circle fill="#0c2944" cx="28" cy="28"'))
    def prepare(src):
        html=(TOOLS/src).read_text()
        html=modify(html,'<!--PLATE-->',(TOOLS/'plate.html').read_text())
        return modify(html,'<!--MARK-->',svg)
    subprocess.run(['node',TOOLS/'moments.cjs','pack',dest],check=True)
    home=prepare('home.html')
    grid=gallery=''
    if film:
        from stream import build_player, dimensions, FPS
        tag=build_player(film,dest,TOOLS,exterior)
        theater=(TOOLS/'film.html').read_text()
        if dimensions(film)[1] < FPS*120:
            home=modify(home,'the two-minute flight film','a preview of the flight film')
            theater=modify(theater,'Saturn V launch through lunar module extraction','Saturn V launch preview')
        else:
            subprocess.run(['node',TOOLS/'shots.cjs','pack',dest],check=True)
            grid="""<a class="shotLink" href="shots.html" aria-label="Camera index">
        <svg viewBox="0 0 24 24" width="21" height="21" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linejoin="round">
            <path d="M2.75 3.5h7v6.25h-7zM14.25 3.5h7v6.25h-7zM2.75 14.25h7v6.25h-7zM14.25 14.25h7v6.25h-7z"/>
        </svg>
        <span>Camera index</span>
    </a>"""
            gallery='<a href="shots.html">Explore all 37 cameras <span aria-hidden="true">→</span></a>'
        home=modify(home,'<!--FILM-->',tag)
        home=modify(home,'</head>','<link rel="stylesheet" href="film.css">\n</head>')
        home=modify(home,'</body>',theater+'\n</body>')
    else:
        home=modify(home,'<!--FILM-->','')
        home=modify(home,' in 3D or watch the two-minute flight film.',' in 3D.')
    (dest/'index.html').write_text(modify(home,'<!--SHOTS-->',grid))
    notes=dest/'notes.html'
    notes.write_text(modify(notes.read_text(),'<!--SHOTS-->',gallery))
    shell=shell[:shell.index('<div id="loading"')]+prepare('load.html')+'</body>\n</html>\n'
    shell=modify(shell,'<style>/*STYLE*/</style>',"""<link rel="icon" type="image/svg+xml" href="mark.svg">
<link rel="stylesheet" href="player.css">
<link rel="stylesheet" href="flight-deck.css">
<script defer src="player.js"></script>""")
    shell=modify(shell,'<div id="hud">','<div id="fieldLoad" hidden><div role="status"><span id="fieldTarget"></span><span id="fieldLabel"></span></div>'
                 '<button type="button" id="fieldRetry" hidden>Retry</button></div>\n<div id="hud" inert>')
    shell=modify(shell,'<div id="brand" aria-label="Apollo 11, Saturn V, AS-506">',
                 '<a id="brand" href="./" aria-label="Apollo 11 home" title="Back to Apollo 11">')
    shell=modify(shell,'    </div>\n    <nav id="modes"', '    </a>\n    <nav id="modes"')
    (dest/'flight.html').write_text(shell)
    home_screen(dest)
    output=sum(p.stat().st_size for p in dest.rglob('*') if p.is_file())
    print(round(output*1e-6,2),'MB packaged')


def home_screen(dest):
    subprocess.run(['node',TOOLS/'icons.cjs',dest],check=True)
    manifest={
        'name':'Apollo 11 · Saturn V','short_name':'Apollo 11','lang':'en',
        'start_url':'./','scope':'./','display':'standalone','orientation':'any',
        'background_color':'#0b1926','theme_color':'#0b1926',
        'icons':[{'src':f'app-{n}.png','sizes':f'{n}x{n}','type':'image/png',
                  'purpose':'any maskable' if n==512 else 'any'} for n in [192,512]],
        'shortcuts':[{'name':'Enter simulation','url':'flight.html'},
                     {'name':'Flight notes','url':'notes.html'}]
    }
    if (dest/'shots.html').is_file():
        manifest['shortcuts'].append({'name':'Camera index','url':'shots.html'})
    (dest/'app.webmanifest').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
    links="""<link rel="manifest" href="app.webmanifest" crossorigin="use-credentials">
<link rel="apple-touch-icon" sizes="180x180" href="app-180.png">
<meta name="apple-mobile-web-app-title" content="Apollo 11">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
</head>"""
    # A home-screen shortcut can retain an old script after a site update.
    # Keep the HTML and its asset manifest in the same generation.
    versions={p.name:hashlib.sha256(p.read_bytes()).hexdigest()[:16]
              for p in dest.iterdir() if p.suffix in {'.js','.css'}}
    for page in dest.glob('*.html'):
        html=modify(page.read_text(),'</head>',links)
        for asset,revision in versions.items():
            html=html.replace(f'"{asset}"',f'"{asset}?v={revision}"')
        page.write_text(html)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cache',type=Path,default=Path(tempfile.gettempdir())/'apollo-maps')
    p.add_argument('--film',type=Path,help='optional H.264 film for the built-in film player')
    p.add_argument('--exterior',type=Path,help='exterior-only stereo WAV for the film soundtrack menu')
    p.add_argument('--out',type=Path,default=SITE/'dist')
    p.add_argument('--keep-previous',action='store_true',help='retain media for already-open local preview tabs')
    args=p.parse_args()
    if args.exterior and not args.film:p.error('--exterior requires --film')
    args.out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='apollo-site-') as work:
        tree=Path(work)
        pack(tree,args.cache,args.film,args.exterior)
        # Publish each asset before its manifest. A failed build leaves the
        # previous version of the preview untouched.
        for src in sorted(tree.rglob('*'),key=lambda t:t.suffix=='.html'):
            target=args.out/src.relative_to(tree)
            if src.is_dir():target.mkdir(parents=True,exist_ok=True)
            else:
                if target.exists() and target.stat().st_size==src.stat().st_size and target.read_bytes()==src.read_bytes():continue
                partial=target.with_name('.'+target.name+'.next')
                shutil.copyfile(src,partial)
                os.replace(partial,target)
        # An inventory in the build cache owns stale files. Never delete
        # anything maintained by hand in the hosting checkout.
        record=args.cache/('output-'+hashlib.sha256(str(args.out.resolve()).encode()).hexdigest()[:16]+'.json')
        current={str(p.relative_to(tree)) for p in tree.rglob('*') if p.is_file()}
        if record.is_file():
            stale=set(json.loads(record.read_text()))-current
            if args.keep_previous:current.update(stale)
            else:
                for name in stale:
                    target=(args.out/name).resolve()
                    if target.is_relative_to(args.out.resolve()) and target.is_file():
                        target.unlink()
                        if target.parent.name.startswith('movie-') and not any(target.parent.iterdir()):
                            target.parent.rmdir()
        record.write_text(json.dumps(sorted(current)))


if __name__=='__main__':main()
