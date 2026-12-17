// On the same phone viewport, compare both the rendered image and each
// channel of the recovered volume before any lighting or compositing.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright'),sharp=require('sharp');
const {open,root}=require('./site.cjs');
const binary=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
const results=process.env.SHOTS||require('node:os').tmpdir();
async function setup(page){
    await page.goto(new URL('flight.html?frame=1290&test&meter',root).href);
    await page.waitForFunction(()=>window.preview?.player.idling&&!preview.player.awaitingAir);
    const active=await page.evaluate(()=>!!preview.device.staging);
    assert(active,'Staging program unavailable');
}
async function compare(page,t){
    await page.evaluate(t=>{
        const p=preview.player;
        p.setPlayback(false);p.pacing.level=3;p.scrubbing=true;p.seek(t);p.draw();
    },t);
    await page.waitForFunction(()=>!preview.player.awaitingAir&&!preview.player.needsRender);
    const {GPU,CPU,error,metrics,rendered,rows}=await page.evaluate(()=>{
        const {player:p,device:d}=preview,g=d.g;
        const field=d.staging;
        if(!d.stageRaster||d.stageFieldTime!==p.time)throw Error('Missing GPU volume at '+p.time);
        function snap(){
            p.draw();
            return d.canvas.toDataURL('image/png').split(',')[1];
        }
        const GPU=snap();
        const atlas=field.targets[1];
        d.target(atlas);
        const img=new Uint8Array(atlas.w*atlas.h*4);
        g.readPixels(0,0,atlas.w,atlas.h,g.RGBA,g.UNSIGNED_BYTE,img);
        d.target(null);
        const rows=d.e.stageCount();
        const bytes=new Uint8Array(d.memory,d.e.stagingField(),76*76*102*4);
        const metrics=[0,1].map(channel=>{
            let sum=0,total=0,delta=0,absolute=0,big=0,peak=0,present=0;
            for(let z=0;z<102;z++){
                const base=((z%17)+Math.floor(z/17)*atlas.w)*76;
                for(let y=0;y<76;y++)for(let x=0;x<76;x++){
                    const a=img[(base+y*atlas.w+x)*4+channel],b=bytes[((z*76+y)*76+x)*4+channel];
                    const q=Math.abs(a-b);
                    sum+=a*a;total+=b*b;delta+=q*q;absolute+=q;
                    if(a||b)present++;
                    if(q>3)big++;
                    peak=Math.max(peak,q);
                }
            }
            return {fraction:(sum-total)/Math.max(1,total),relative:Math.sqrt(delta/Math.max(1,total)),
                mean:absolute/Math.max(1,present),big,peak,present};
        });
        const rendered=field.renders;
        d.staging=null;
        const CPU=snap();
        if(d.stageRaster)throw Error('Stayed on GPU after switching modes');
        d.staging=field;
        const repeat=snap();
        if(GPU!==repeat||!d.stageRaster||field.renders!==rendered+1)
            throw Error('Replay changed the reconstructed staging volume');
        return {metrics,GPU,CPU,error:g.getError(),rendered,rows};
    });
    assert.equal(error,0);
    const name=path.join(results,'stage-'+String(t).replace('.','_'));
    const extract=async(src,tag)=>{
        const data=Buffer.from(src,'base64');
        fs.writeFileSync(name+'-'+tag+'.png',data);
        return sharp(data).removeAlpha().raw().toBuffer();
    };
    const a=await extract(GPU,'gpu'),b=await extract(CPU,'cpu');
    let err=0,high=0;
    for(let i=0;i<a.length;i++){
        const d=a[i]-b[i];
        err+=d*d;high+=Math.abs(d)>8;
    }
    const rms=Math.sqrt(err/a.length);
    console.log(t,rows,'emitters, frame',rendered,'RMS',rms.toFixed(4),'voxels',metrics.map(c=>
        [c.fraction,c.relative,c.mean,c.peak,c.big].map(n=>Number(n.toFixed(5))).join('/')).join(' • '));
    for(const c of metrics){
        if(c.present>100){
            assert(Math.abs(c.fraction)<.025,'Staging energy drift at '+t);
            assert(c.relative<.045,'Staging density error at '+t);
        }
    }
    assert(rms<1.6&&high/a.length<.002,'Visible difference between staging methods');
    return {t,rows,rms,high,metrics};
}
async function timed(page,useGPU){
    // Same camera and quality through the worst interval. Force the first
    // submission to finish so no old work is charged to the next trial.
    return page.evaluate(async useGPU=>{
        const {player:p,device:d}=preview,g=d.g;
        const staging=d.staging,pixel=new Uint8Array(4);
        const flush=()=>g.readPixels(0,0,1,1,g.RGBA,g.UNSIGNED_BYTE,pixel);
        if(!useGPU)d.staging=null;
        p.scrubbing=true;p.pacing.level=3;p.seek(162.358);p.draw();flush();
        const begin=performance.now();
        const cost=[];
        for(let i=0;i<48;i++){
            p.time=162.4+i/30;
            const start=performance.now();
            p.draw();
            const sent=performance.now();
            flush();
            cost.push([sent-start,performance.now()-start]);
            if(i%6===5)await new Promise(r=>setTimeout(r,0));
        }
        d.staging=staging;
        if(g.getError()!==0)throw Error('GL fault during timing');
        return {useGPU,cost,elapsed:performance.now()-begin};
    },useGPU);
}
async function check(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(70000);
        await setup(page);
        const data=[];
        for(const t of [162.17,162.35,162.57,162.764,162.92,163.27,163.9,164.85,166.03,166.65,162.764])
            data.push(await compare(page,t));
        assert.deepEqual(data.at(-1),data[3]);
        const times=[];
        for(const use of [false,true,true,false])times.push(await timed(page,use));
        for(const use of [false,true]){
            const sample=times.filter(x=>x.useGPU===use).flatMap(x=>x.cost);
            console.log(use?'GPU':'CPU','submit and draw-through-readback ms',
                [0,1].map(i=>sample.map(a=>a[i]).sort((a,b)=>a-b)).map(a=>[a[48],a[90],a[95]].map(k=>k.toFixed(2)).join('/')));
        }
        fs.writeFileSync(path.join(results,'stage-compare.json'),JSON.stringify({data,times},null,2));
        await page.evaluate(()=>{
            const {player:p,device:d}=preview;
            p.scrubbing=true;p.seek(162.8);p.draw();
            if(!d.stageRaster||!d.staging.targets)throw Error('Missing stage targets');
            p.scrubbing=false;p.draw();
            if(d.stageRaster||d.staging.targets)throw Error('Did not revert on pause');
            p.scrubbing=true;p.seek(162.8);p.draw();
            p.seek(167);p.draw();
            if(d.staging.targets||d.tex.stagingMap||d.stageFieldTime!=null)throw Error('Buffers after exit');
        });
        assert(!errors.length,errors.join('\n'));
        console.log('Checked both fields, reverse seeks, pause and resource release');
    }finally{await browser.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1});
