// Check a 1/48 second exposure that crosses a streaming boundary. The
// center is in lightoff-01. Only the last part of the shutter needs -02.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {chromium}=require('playwright');
const {open,launch,snapshot}=require('./site.cjs');
const mac=process.platform==='darwin';
const binary=process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
async function test(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    let release;
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(75000);
        const wait=new Promise(r=>release=r);
        let loads=0;
        await page.route('**/flight/lightoff-02-*.bin',async route=>{
            loads++;
            await wait;await route.continue();
        });
        const program=page.waitForResponse('**/player.js*');
        await launch(page);
        const source=await (await program).text();
        const files=JSON.parse(source.match(/^const files=(.*);$/m)[1]);
        // Block boundaries depend on the compressed volume layout.
        // Place the center four milliseconds before interpolation begins.
        const t=files.shared['lightoff-01'].keys.at(-1)-.004;
        const tap=key=>page.locator('#'+key).tap();
        const complete=()=>page.waitForFunction(()=>{
            const p=preview.player;
            return !p.needsRender&&!p.awaitingAir&&p.still&&p.still.n===p.still.i;
        });
        const select=(key,val)=>page.locator('#'+key).selectOption(String(val));
        await page.evaluate(t=>{
            const p=preview.player,d=p.gpu;
            p.setPlayback(false);p.seek(t);
            p.c[7]=.211;p.c[8]=.048;p.c[9]=.235;p.c[11]=-.427;
            window.times=[];
            const render=d.render.bind(d);
            d.render=arg=>{
                if(arg&&arg.step>0)window.times.push(d.ctrl[0]);
                return render(arg);
            };
        },t);
        await complete();
        assert.equal(loads,0);
        await tap('options');
        await select('aperture',4);
        const request=page.waitForRequest('**/flight/lightoff-02-*.bin');
        await select('shutter',48);
        await request;
        await page.waitForFunction(()=>preview.player.awaitingAir);
        await page.evaluate(()=>preview.player.saveFrame());
        const download=page.waitForEvent('download');
        await page.waitForTimeout(270);
        const status=await page.evaluate(()=>{
            const p=preview.player;
            return [p.time,p.awaitingAir,!!p.deferredPhoto,window.times.length];
        });
        assert.deepEqual(status,[t,true,true,0]);
        release();
        await complete();
        const result=await page.evaluate(()=>{
            const p=preview.player,d=p.gpu,s=p.still;
            if(p.state.some((v,i)=>v!==s.readings[i])||p.c.some((v,i)=>v!==s.control[i]))throw Error('Clock moved');
            return {sec:s.duration,iris:s.lens.iris,n:s.n,times:window.times,error:d.g.getError()};
        });
        assert.equal(result.sec,1/48);assert.equal(result.iris,4);assert.equal(result.error,0);
        assert.equal(result.n,32);assert.equal(result.times.length,result.n);
        for(let i=0;i<result.n;i++)assert(Math.abs(result.times[i]-t-((i+.5)/result.n-.5)/48)<1e-12);
        const sharp=require('sharp');
        const raw=image=>sharp(image).ensureAlpha().raw().toBuffer();
        const pixels=async()=>{
            const encoded=await page.evaluate(()=>{
                const d=preview.device;
                d.develop(d.negative);
                return d.canvas.toDataURL().split(',')[1];
            });
            return raw(Buffer.from(encoded,'base64'));
        };
        const exposed=await pixels();
        const saved=await raw(fs.readFileSync(await (await download).path()));
        assert.ok(saved.equals(exposed),'Download and negative must agree');
        await tap('options');
        assert.match(await page.locator('#photoReading').innerText(),/1\/48 s.*4\.0.*32 samples/);
        await snapshot(page,'phone-shutter');
        await select('shutter',-1);
        await complete();
        assert.ok(!(await pixels()).equals(exposed),'Freeze and long shutter must differ');
        await select('shutter',48);
        await complete();
        assert.ok((await pixels()).equals(exposed),'Open/close shutter must replay');
        assert.equal(loads,1);
        await select('quality','fast');
        assert(await page.locator('#shutter').isDisabled());
        await select('quality','auto');
        assert(await page.locator('#shutter').isEnabled());
        await select('quality','cinema');
        await select('aperture',0);
        await select('shutter',0);
        await complete();
        assert(await page.locator('#shutter').isEnabled());
        assert.match(await page.locator('#photoReading').innerText(),/1\/\d+ s.*32 samples/);
        await page.setViewportSize({width:320,height:568});
        await page.waitForTimeout(300);
        const overflow=await page.evaluate(()=>{
            const box=document.querySelector('#menuContent');
            return box.scrollWidth-box.clientWidth;
        });
        assert(overflow<=1,'Horizontal settings scroll '+overflow);
        await snapshot(page,'small-shutter');
        assert.deepEqual(errors,[]);
        console.log('Confirmed streamed shutter, frozen time, downloaded pixels, re-exposure and controls.');
    }finally{release?.();await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
