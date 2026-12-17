// Check every wave layer through the live WebGL array, independently
// of the color transform. Readbacks are confined to this test.
const {chromium}=require('playwright'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const {open,root}=require('./site.cjs');
const binary=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
async function check(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    const errors=[];
    try{
        const page=await open(browser,true,errors);
        page.on('console',m=>{if(m.type()==='warning'&&m.text().includes('surface waves'))console.log(m.text())});
        // Compare the integrated ground view at the same motion scale.
        // Switching to C++ at unchanged time must invalidate both caches.
        await page.goto(new URL('flight.html?frame=534&test&meter',root).href);
        await page.waitForFunction(()=>window.preview?.player.idling&&!preview.player.awaitingAir);
        const image=await page.evaluate(()=>{
            const {device:d,player:p}=preview,g=d.g,field=d.waves;
            if(!field)throw Error('GPU wave support missing');
            p.setPlayback(false);p.pacing.level=3;p.scrubbing=true;
            const draw=(gpu)=>{
                d.waves=gpu?field:null;p.draw();
                if(d.pondRaster!==gpu||d.waveRaster!==gpu||d.pondTime!==p.time||d.waveTime!==p.time)
                    throw Error('Motion did not request both water fields at '+p.time);
                if(g.getError())throw Error('WebGL error at the lagoon');
                return d.canvas.toDataURL('image/png').split(',')[1];
            };
            const accelerated=draw(true),cpu=draw(false),repeat=draw(true);
            return {accelerated,cpu,repeated:accelerated===repeat};
        });
        assert(image.repeated,'GPU exposure changed after switching solvers');
        const pixels=async base64=>require('sharp')(Buffer.from(base64,'base64')).removeAlpha().raw().toBuffer();
        const a=await pixels(image.accelerated),b=await pixels(image.cpu);
        let squared=0,large=0;
        for(let i=0;i<a.length;i++){
            const x=a[i]-b[i];
            squared+=x*x;large+=Math.abs(x)>12;
        }
        const rms=Math.sqrt(squared/a.length);
        console.log('Lagoon view RMS',rms.toFixed(4),'errors above 12',large);
        assert(rms<.8&&large<a.length*.0002,'Visible error in the lagoon reflection');
        const cases=await page.evaluate(()=>{
            const {device:d,player:p}=preview,g=d.g,solver=d.waves;
            p.setPlayback(false);p.needsRender=false;
            if(!solver)throw Error('GPU wave program missing');
            const size=128*128*4,results=[],held=[];
            for(const time of [5.2475,-24.41,1.51,3.036,84.713,543.21,1214.1,5.2475]){
                const pond=time<90;
                const atlantic=d.e.waveSurface(time);
                const lagoon=pond?d.e.lagoonSurface(time):0;
                if(!solver.solve(time,pond))throw Error('Wave computation failed');
                const errors=[];
                for(let j=0;j<(pond?7:4);j++){
                    const channel=j<4?j:j-4;
                    d.target(solver.destinations[+(j>=4)]);
                    g.readBuffer(g.COLOR_ATTACHMENT0+channel);
                    const a=new Uint8Array(size);
                    g.readPixels(0,0,128,128,g.RGBA,g.UNSIGNED_BYTE,a);
                    const b=new Uint8Array(d.memory,(j<4?atlantic:lagoon)+channel*size,size);
                    let square=0,max=0,absolute=0,replayed=true;
                    for(let i=0;i<size;i++){
                        const delta=Math.abs(a[i]-b[i]);
                        absolute+=delta;square+=delta*delta;max=Math.max(delta,max);
                        if(time===5.2475&&held[j]&&held[j][i]!==a[i])replayed=false;
                    }
                    if(!held[j])held[j]=a;
                    errors.push({max,rms:Math.sqrt(square/size),mae:absolute/size,replayed});
                }
                results.push({time,errors});
                if(g.getError())throw Error('GL error '+time);
            }
            d.target(null);
            return results;
        });
        for(const {time,errors} of cases){
            const max=key=>Math.max(...errors.map(v=>v[key]));
            console.log('Wave layers',time,errors.length,'peak',max('max'),'worst RMS',max('rms').toFixed(4),'MAE',max('mae').toFixed(5));
            assert(errors.every(v=>v.replayed),'Seek changed water state');
            assert(max('max')<=2&&max('rms')<(time<90?.114:.29),'Spectral disagreement at '+time);
        }
        const trials=await page.evaluate(async()=>{
            const d=preview.device,g=d.g,solver=d.waves,old=d.ctrl[0],motion=d.motion;
            const backup=d.frame.slice(),stamp=new Uint8Array(4),trials=[];
            const sync=()=>g.readPixels(0,0,1,1,g.RGBA,g.UNSIGNED_BYTE,stamp);
            Object.assign(d.frame,{3:.42,7:1,8:0,9:-1,10:0,12:0,13:1,14:0,15:5,20:720,22:330});
            d.motion={};
            for(const pond of [false,true])for(const gpu of [false,true,true,false]){
                d.frame[69]=pond?0:2;d.frame[20]=pond?720:40000;
                d.waves=gpu?solver:null;
                const costs=[];
                const start=performance.now();
                for(let i=0;i<74;i++){
                    d.ctrl[0]=-2+i/30;
                    const t=performance.now();
                    d.waterWaves();
                    const submitted=performance.now();
                    sync();
                    if(i>=2)costs.push([submitted-t,performance.now()-t]);
                    if(d.waveRaster!==gpu||d.waveTime!==d.ctrl[0]||pond&&d.pondRaster!==gpu||
                       (d.pondTime===d.ctrl[0])!==pond)
                        throw Error('Wrong wave source');
                    if(i%11===0)await new Promise(r=>setTimeout(r,0));
                }
                trials.push({pond,gpu,costs,elapsed:performance.now()-start});
            }
            d.waves=solver;
            d.ctrl[0]=3.725;
            d.frame[69]=2;d.frame[15]=1430;d.frame[96]=800;
            d.waterWaves();
            if(!d.waveRaster||!d.pondRaster||d.pondTime!==d.ctrl[0])throw Error('Missing aerial GPU waves');
            const count=solver.renders;
            d.waterWaves();
            if(solver.renders!==count)throw Error('Unchanged frame was recomputed');
            d.motion=null;
            d.waterWaves();
            if(d.waveRaster||d.pondRaster)throw Error('C++ still missing');
            d.motion={};
            d.frame[96]=290;d.ctrl[0]+=.05;
            d.waterWaves();
            if(d.pondTime===d.ctrl[0]||d.waveTime!==d.ctrl[0])throw Error('Subpixel pond recomputed');
            const below=solver.renders;
            d.frame[9]=1;d.ctrl[0]+=.05;
            d.waterWaves();
            if(solver.renders!==below)throw Error('Computed water above horizon');
            d.frame[15]=315000;d.waterWaves();
            if(solver.targets)throw Error('Did not release on leaving the Earth');
            d.frame.set(backup);d.motion=motion;d.ctrl[0]=old;
            d.waveTime=null;d.pondTime=null;
            if(g.getError())throw Error('GL error during trial');
            return trials;
        });
        for(const pond of [false,true])for(const gpu of [false,true]){
            const costs=trials.filter(v=>v.pond===pond&&v.gpu===gpu).flatMap(v=>v.costs);
            console.log(pond?'Lake + sea':'Sea',gpu?'GPU':'CPU','submit, readback ms',
              [0,1].map(i=>costs.map(r=>r[i]).sort((a,b)=>a-b))
                   .map(r=>[r[72],r[136],r.at(-1)].map(x=>x.toFixed(2)).join('/')).join(' '));
        }
        const out=process.env.SHOTS||require('node:os').tmpdir();
        fs.writeFileSync(path.join(out,(process.env.RUN_NAME||'wave')+'-results.json'),JSON.stringify({cases,trials}));
        assert(!errors.length,errors.join('\n'));
        console.log('Verified wave replay, pause, visibility and GPU release');
    }finally{await browser.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1});
