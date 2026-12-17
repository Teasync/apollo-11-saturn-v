// Force delayed, short and out-of-order data delivery. Verify visual
// identity before/after page-out and after a complete context rebuild.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {open,launch,snapshot}=require('./site.cjs');
const bin=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
async function run(){
    const browser=await chromium.launch({executablePath:bin,headless:true,
        args:['--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(30000);
        let count=0,release;
        const delayed=new Promise(resolve=>release=resolve);
        await page.route('**/flight/lightoff-00-*.bin',async route=>{
            const n=++count;
            if(n===1){
                await route.fulfill({status:200,body:Buffer.from([22,42,66])});
                return;
            }
            if(n===2)await delayed;
            await route.continue();
        });
        const signature=()=>page.evaluate(()=>{
            const p=preview.player,d=p.gpu,g=d.g;
            if(p.awaitingAir||p.failed)throw Error('Not renderable');
            p.draw();
            const data=new Uint8Array(4*d.w*d.h);
            g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,data);
            let hash=0,min=255,max=0;
            for(const value of new Uint32Array(data.buffer)){
                hash=(Math.imul(hash,31)+value)|0;
                min=Math.min(min,value&255);max=Math.max(max,value&255);
            }
            return {hash,min,max,time:p.time,err:g.getError(),
                volumes:[d.fluid,d.vents,d.startup].map(v=>v.slots.length)};
        });
        const seek=async t=>{
            await page.evaluate(t=>{const p=preview.player;p.seek(t);p.draw()},t);
            await page.waitForFunction(()=>!preview.player.awaitingAir);
            const snap=await signature();
            assert(snap.time===t&&snap.err===0&&snap.max>25&&snap.min!==snap.max,JSON.stringify(snap));
            return snap;
        };
        await launch(page);
        const cold=await signature();
        assert.deepEqual(cold.volumes,[0,2,0]);
        // Start the actual Web Audio graph in a touch handler, then request
        // an ignition frame before its 3D field is available.
        await page.locator('#play').tap();
        await page.waitForFunction(()=>preview.player.audio.active);
        await page.evaluate(()=>{const p=preview.player;p.seek(-3.19);p.draw()});
        await page.waitForFunction(()=>preview.player.awaitingAir);
        const held=await page.evaluate(()=>new Promise(resolve=>{
            const p=preview.player,a=performance.now(),t=p.time;
            let frames=0,delta=0,loud=false;
            function tick(){
                delta=Math.max(delta,Math.abs(t-p.time));
                loud ||= p.audio.active;
                frames++;
                if(performance.now()-a<1350)requestAnimationFrame(tick);
                else resolve({frames,delta,loud,waiting:p.awaitingAir,advancing:p.playing});
            }
            requestAnimationFrame(tick);
        }));
        assert.equal(count,2);
        assert(held.frames>3&&held.delta===0&&!held.loud&&held.waiting&&held.advancing,JSON.stringify(held));
        console.log('Timed hold with damaged first response',held);
        await snapshot(page,'waiting-ignition');
        release();
        await page.waitForFunction(()=>!preview.player.awaitingAir&&preview.player.audio.active&&preview.player.time>-3.16);
        await page.evaluate(()=>preview.player.setPlayback(false));
        const first=await seek(-2.67),launching=await seek(5.14);
        assert.deepEqual(first.volumes,[2,2,2]);
        assert.deepEqual(launching.volumes,[2,2,0]);
        const space=await seek(15439.2);
        assert.deepEqual(space.volumes,[0,0,0]);
        // Rapidly exit the scheduled load to catch stale commits.
        await page.evaluate(()=>{
            const p=preview.player;
            p.seek(-3.1);p.draw();p.seek(15439.2);p.draw();
        });
        assert.deepEqual(await signature(),space);
        assert.deepEqual(await seek(5.14),launching);
        assert.deepEqual(await seek(-2.67),first);
        assert.deepEqual(await seek(-20),cold);
        assert.deepEqual(await seek(-2.67),first);
        console.log('Deterministic across seeks',cold.hash,first.hash,launching.hash,space.hash);
        async function restore(label,expected){
            const reset=await page.evaluate(()=>{
                const p=preview.player;
                window.recover=preview.device.g.getExtension('WEBGL_lose_context');
                if(!window.recover)return false;
                // Exercise an interrupted multi-sample exposure, including
                // the in-flight GL sync object that belongs to this device.
                p.draw();
                if(p.still){
                    p.refine(p.still.at+20);
                    if(!p.still.fence)throw Error('No pending exposure');
                }
                window.recover.loseContext();
                return true;
            });
            if(!reset)return;
            await page.waitForFunction(()=>preview.player.failed);
            await page.waitForTimeout(380);
            await page.evaluate(()=>window.recover.restoreContext());
            await page.waitForFunction(()=>!preview.player.failed&&!preview.player.awaitingAir,null,{timeout:65000});
            assert.deepEqual(await signature(),expected);
            console.log(label,'exact after GL reset',expected.hash);
        }
        await restore('Ignition',first);
        await restore('Pad light',await seek(-20));
        await page.evaluate(()=>{
            const p=preview.player;
            p.seek(543.7,true);p.seek(p.state[24]+.652);p.draw();
        });
        await page.waitForFunction(()=>!preview.player.awaitingAir);
        await page.evaluate(()=>{
            const p=preview.player;
            if(p.focus!==1||p.gpu.frame[107]!==2)throw Error('No impact volume');
        });
        await restore('Ocean spray',await signature());
        // Exhaust the automatic retries on a single new interval. Leave
        // the simulation running, then recover the exact pose in place.
        let attempts=0;
        await page.route('**/flight/expansion-*.bin',async route=>{
            if(++attempts<=3)await route.fulfill({status:200,body:Buffer.from('incomplete')});
            else await route.continue();
        });
        const pose=await page.evaluate(()=>{
            const p=preview.player;
            p.seek(66.3,true);p.focus=0;p.mode=2;p.c[7]=.916;p.c[8]=.14;p.c[9]=.67;
            p.draw();return [p.time,...p.c.slice(7,10)];
        });
        await page.locator('#fieldRetry').waitFor({state:'visible'});
        await snapshot(page,'retry-field');
        assert.equal(attempts,3);
        assert(await page.evaluate(()=>preview.player.awaitingAir&&!preview.player.failed));
        const captures=[];
        page.on('download',d=>captures.push(d));
        await page.keyboard.press('s');
        assert(await page.evaluate(()=>!!preview.player.deferredPhoto));
        assert.equal(await page.locator('#fieldTarget').textContent(),'T+00:01:06.30');
        assert.equal(captures.length,0);
        const saved=page.waitForEvent('download',{timeout:65000});
        await page.locator('#fieldRetry').tap();
        await page.waitForFunction(()=>!preview.player.awaitingAir);
        assert.equal(attempts,4);
        assert.deepEqual(await page.evaluate(()=>{
            const p=preview.player;return [p.time,...p.c.slice(7,10)];
        }),pose);
        const result=await saved;
        assert.equal(result.suggestedFilename(),'Apollo-11_T+00-01-06.30.png');
        const file=require('node:fs').readFileSync(await result.path());
        const exact=await page.evaluate(()=>{
            const p=preview.player,d=p.gpu;
            if(p.deferredPhoto||p.still?.i!==4)throw Error('Exposure incomplete');
            d.develop(d.negative);
            return d.canvas.toDataURL().split(',')[1];
        });
        const sharp=require('sharp');
        const pixels=b=>sharp(b).removeAlpha().raw().toBuffer();
        assert((await pixels(file)).equals(await pixels(Buffer.from(exact,'base64'))));
        assert.equal(captures.length,1);
        console.log('Saved the complete four-sample frame after retry');
        const resumed=await signature();
        assert(resumed.err===0&&resumed.max>resumed.min&&resumed.time===66.3);
        console.log('Retry retained the pose at Mach 1',pose);
        assert(!errors.length,errors.join('\n'));
    }finally{await browser.close()}
}
run().catch(e=>{console.error(e);process.exitCode=1});
