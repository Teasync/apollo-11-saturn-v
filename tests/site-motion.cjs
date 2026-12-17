// Run with the same 390 x 844 touch viewport before and after a build.
// Time from draw to draw in real playback, including waits on the GPU,
// rather than counting JS submissions. Report each interval separately.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const {open,launch}=require('./site.cjs');
const mac=process.platform==='darwin';
const binary=process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
const out=process.env.SHOTS||require('os').tmpdir(),reference=process.argv.includes('--reference');
const long=process.argv.includes('--long'),only=process.argv.includes('--plume');
const restricted=process.argv.includes('--fallback');
const nearest=process.argv.includes('--nearest');
const tag=process.env.RUN_NAME||(reference?'before':'motion');
const scenes=[[-20,2],[-3.35,2.4],[.25,3.5],[5.3,2.15],[19.1,2],[64.8,2.2],[117,2.15],[162.4,2.5],[720,2],[12041,2]];
const stats=values=>{
    const a=values.toSorted((a,b)=>a-b);
    const first=q=>Math.round(10*a[Math.floor(q*(a.length-1))])/10;
    return [first(.5),first(.95),first(1)];
};
async function check(page,condition){
    await page.waitForFunction(()=>preview.player.failed||
        (!preview.player.needsRender&&!preview.player.awaitingAir&&!preview.player.gpu.g.isContextLost()));
    assert(!await page.evaluate(()=>preview.player.failed),condition);
}
async function run(page,t,len){
    await page.evaluate(t=>{
        const p=preview.player;
        p.audio.muted=true;p.setPlayback(false);
        p.scrubbing=true;p.seek(t);
        p.draw();
    },t);
    await check(page,'loading '+t);
    const record=await page.evaluate(async({t,len})=>{
        const p=preview.player,d=p.gpu,g=d.g;
        const read=()=>{
            const w=d.w,h=d.h,stamp=new Uint8Array(16*16*4);
            g.readPixels((w>>1)-8,(h>>1)-8,16,16,g.RGBA,g.UNSIGNED_BYTE,stamp);
            if(g.getError()||g.isContextLost())throw Error('GL failure while profiling');
            return stamp;
        };
        read();
        p.scrubbing=false;
        const old=d.render,log=[],before=d.padAhead?.hits||0,misses=d.padAhead?.misses||0;
        const parcels=d.parcels?.renders||0,staging=d.staging?.renders||0;
        const clock=performance.now();
        return new Promise((resolve,reject)=>{
            const timeout=setTimeout(()=>reject(Error('Playback stalled at '+p.time)),35000);
            d.render=function(x){
                const start=performance.now();
                const y=old.call(this,x);
                if(!x&&p.playing){
                    log.push([p.time,start,performance.now()-start,d.w,d.h,d.ctrl[13]]);
                    if(p.time>=t+len&&log.length>=5){
                        clearTimeout(timeout);
                        d.render=old;
                        const fields={cached:(d.padAhead?.hits||0)-before,inline:(d.padAhead?.misses||0)-misses,
                            rasters:(d.parcels?.renders||0)-parcels,clouds:(d.staging?.renders||0)-staging};
                        queueMicrotask(()=>{
                            try{
                                const elapsed=performance.now()-clock;
                                read();
                                p.setPlayback(false);
                                resolve({elapsed,log,fields});
                            }catch(e){reject(e)}
                        });
                    }
                }
                return y;
            };
            p.setPlayback(true);
        });
    },{t,len});
    const {log,fields}=record;
    const first=log[0],last=log.at(-1);
    const dt=log.slice(1).map((x,i)=>x[1]-log[i][1]);
    assert(dt.every(d=>d>0));
    for(let i=1;i<log.length;i++)assert(log[i][0]>=log[i-1][0]);
    const fps=(1000*(log.length-1)/(last[1]-first[1])).toFixed(1);
    const times=stats(dt),submit=stats(log.slice(1).map(x=>x[2]));
    console.log(t,fps+'fps',times.join('/'),'ms CPU',submit.join('/'),'end',last.slice(3).join('x'),JSON.stringify(fields));
    return {t,fps,times,submit,...record};
}
async function compare(page,t){
    await page.evaluate(t=>{
        const p=preview.player;
        p.setPlayback(false);p.pacing.level=3;p.scrubbing=true;p.seek(t);p.draw();
    },t);
    await check(page,'plume '+t);
    const shots=await page.evaluate(()=>{
        const {player:p,device:d}=preview,g=d.g;
        const field=d.parcels;
        if(!field||!d.motion||!field.targets)throw Error('GPU path inactive at '+p.time);
        const snap=()=>{
            p.draw();
            const error=g.getError();if(error)throw Error('GPU error '+error);
            return d.canvas.toDataURL('image/png').split(',')[1];
        }
        const read=snap();
        const target=field.targets[2];
        d.target(target);
        const a=new Uint8Array(target.w*target.h*4);
        g.readPixels(0,0,target.w,target.h,g.RGBA,g.UNSIGNED_BYTE,a);
        d.target(null);
        let total=0,n=0;
        for(let i=0;i<a.length;i+=4){total+=a[i];n+=(a[i]>0)}
        if(!n||!total)throw Error('Empty deposited field');
        d.parcels=null;
        const exact=snap();
        d.parcels=field;
        const repeat=snap();
        return {read,exact,repeat,total,n};
    });
    const sharp=require('sharp'),a=Buffer.from(shots.read,'base64'),b=Buffer.from(shots.exact,'base64');
    assert(a.equals(Buffer.from(shots.repeat,'base64')),'Repeated GPU plume changed');
    const name=path.join(out,tag+'-'+String(t).replaceAll('.','_'));
    fs.writeFileSync(name+'-gpu.png',a);fs.writeFileSync(name+'-cpu.png',b);
    const raw=x=>sharp(x).removeAlpha().raw().toBuffer(),x=await raw(a),y=await raw(b);
    let sq=0,n=0,large=0;
    for(let i=0;i<x.length;i++){
        const d=x[i]-y[i];sq+=d*d;n+=d!==0;large+=Math.abs(d)>32;
    }
    assert(n>0,'No visible difference switching solvers at '+t);
    const rmse=Math.sqrt(sq/x.length),diff=large/x.length;
    console.log('GPU field',t,'populated',shots.n,'RGB RMS',rmse.toFixed(3),'over 32 levels',diff.toFixed(5));
    assert(rmse<12&&diff<.045,'Visible plume mismatch');
}
async function main(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(65000);
        if(nearest)await page.addInitScript(()=>{
            const p=WebGL2RenderingContext.prototype,enable=p.getExtension;
            p.getExtension=function(name){
                return name==='OES_texture_float_linear'?null:enable.call(this,name);
            };
        });
        if(restricted)await page.addInitScript(()=>{
            // Emulate worker-src 'none' and a device that only supports
            // unit-sized points. Both optional paths should be bypassed.
            globalThis.Worker=class extends Worker{
                constructor(url,...args){
                    if(String(url).includes('steam-'))throw new DOMException('Blocked','SecurityError');
                    super(url,...args);
                }
            };
            const p=WebGL2RenderingContext.prototype,get=p.getParameter;
            p.getParameter=function(key){
                return key===this.ALIASED_POINT_SIZE_RANGE?new Float32Array([1,1]):get.call(this,key);
            };
        });
        await launch(page);
        const status=await page.evaluate(()=>{
            const {player:p,device:d}=preview;
            return [p.quality,d.mobile,!!d.hdr,!!d.linear,!!d.parcels,!!p.pacing,d.w,d.h];
        });
        console.log('Phone',status.join(','));
        assert(status[1]);
        if(restricted){
            assert(!status[4]&&status[5]);
            await run(page,5.3,1.4);
            assert(await page.evaluate(()=>preview.device.padAhead.failed));
            await run(page,117,1.4);
            const ok=await page.evaluate(()=>{
                const d=preview.device;
                return d.lastFanTime>=117&&!d.air.flightMaps.raster&&!d.g.getError();
            });
            assert(ok&&!errors.length,errors.join('\n')||'CPU exhaust unavailable');
            const stage=await run(page,162.4,1.8);
            assert.equal(stage.fields.clouds,0);
            const fallbackStage=await page.evaluate(()=>{
                const d=preview.device;
                return !d.staging&&!d.stageRaster&&d.stageFieldTime>162.4&&!d.g.getError();
            });
            assert(fallbackStage,'Missing CPU separation cloud');
            console.log('Full CPU plume, staging and inline smoke survived both restrictions');
            return;
        }
        if(!reference)assert.deepEqual(status.slice(0,6),['auto',true,true,!nearest,true,true]);
        if(!reference)for(const t of [116,129.5,135.4,145,161.3])await compare(page,t);
        if(only)return;
        const data=[];
        for(const [t,len] of scenes){
            const row=await run(page,t,long?len*2:len);
            data.push(row);
            fs.writeFileSync(path.join(out,tag+'-time.json'),JSON.stringify(data));
        }
        if(!reference){
            assert(data.some(x=>x.fields.cached>0),'No worker hits');
            assert(data.find(x=>x.t===117).fields.rasters>0,'No GPU plume');
            assert(data.find(x=>x.t===162.4).fields.clouds>0,'No GPU staging cloud');
            console.log('Low power');
            await page.evaluate(()=>preview.player.pacing.savePower(true));
            const saver=[];
            for(const t of [5.3,117,720]){
                const take=await run(page,t,2.5);
                assert(Number(take.fps)<=21,'20 Hz limit exceeded');
                assert(take.log.every(x=>x[3]*x[4]<345000),'Low power pixel cap exceeded');
                saver.push(take);
            }
            fs.writeFileSync(path.join(out,tag+'-saver.json'),JSON.stringify(saver));
            await page.evaluate(()=>preview.player.pacing.savePower(false));
            await page.waitForFunction(()=>{
                const p=preview.player;
                return !p.playing&&p.still&&p.still.i===p.still.n&&!p.gpu.motion&&p.idling;
            });
            const end=await page.evaluate(()=>{const d=preview.device;return [d.w,d.h,!!d.msaa,d.g.getError()]});
            assert.deepEqual(end.slice(0,2),status.slice(6));assert.equal(end[3],0);
            console.log('Restored while paused',end.join(','));
        }
        assert(!errors.length,errors.slice(-3).join('\n'));
    }finally{await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1});
