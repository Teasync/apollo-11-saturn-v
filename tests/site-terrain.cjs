// Compare mobile map sampling against the full resolution maps at identical
// views. The camera, shader quality, shadow budget and pixel sizes are fixed.
// --portrait instead captures each cut at handset size for a framing pass.
const {root,open}=require('./site.cjs');
const {view,edit}=require('../tools/film/sequence.cjs');
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const {chromium}=require('playwright');
const sharp=require('sharp');
const fallback=process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined;
const transport=process.argv.includes('--transport');
const vertical=process.argv.includes('--portrait');
const phase=Number(process.env.PHASE||.5);
assert(phase>=0&&phase<=1);
const selection=process.env.CUTS?process.env.CUTS.split(',').map(Number):edit.map(s=>s.id);
const skyTimes=[1678.9,1679.5,1680,1681,2175,5044,6359,6360,6361,8160,8878,8879,8880,8881,9179,11400,15422.6,1760,1659];
const frames=vertical?selection.map(i=>edit[i]).map(s=>s.start+Math.round(phase*(s.length-1))):transport?[45,346,350,403,529,584,1015,960,971,974,1044,1116,1290,1392,1698,1939,2097,2297,2823,961,341]:
    [45,652,776,849,1040,1441,1939,2097,2297,2823];
if(transport)frames.push(...skyTimes.map((time,k)=>3000+k));
const out=process.env.SHOTS;
const width=vertical?Number(process.env.VIEW_WIDTH||390):transport?640:960,
      height=vertical?Number(process.env.VIEW_HEIGHT||844):width*9/16;
async function capture(page,tag){
    await page.setViewportSize({width,height});
    // Reuse the same context and GL allocations between plate checks.
    // Replace the URL read with a writable test index, preserving fromFilm.
    if(vertical)await page.route('**/player.js*',async route=>{
        const response=await route.fetch(),src=await response.text();
        const body=src.replace('const filmIndex=', 'let filmIndex=')
            .replace('fromFilm(player);', 'fromFilm(player);window.jump=i=>{filmIndex=i;fromFilm(player)};');
        assert.notEqual(body,src);
        await route.fulfill({response,body});
    });
    await page.goto(new URL('flight.html?test',root).href);
    await page.waitForFunction(()=>!!window.preview,null,{timeout:70000});
    await page.evaluate(()=>{
        const d=preview.device,p=preview.player;
        d.mobile=true;d.adaptive=false;
        p.scrubbing=true;p.resolution=1;p.quality='high';p.still=null;
        d.w=0;d.size(innerWidth,innerHeight);d.ctrl[13]=2;
    });
    for(const n of frames){
        if(transport||vertical)await page.waitForTimeout(1100);
        const c=view(n>=3000?1939:n);
        if(n>=3000)c[0]=skyTimes[n-3000];
        if(vertical)await page.evaluate(n=>{
            const p=preview.player;
            p.cancelStill();window.jump(n);
            p.c[13]=2;p.draw(true);
        },n);
        else await page.evaluate(c=>{
            const p=preview.player;
            p.seek(c[0]);p.mode=c[4];p.focus=c[6];p.presets[p.mode]=c[5];
            p.c.set(c);p.c[13]=2;p.draw(true);
        },c);
        await page.waitForFunction(()=>!preview.player.awaitingAir);
        const snap=await page.evaluate(()=>{
            const {player:p,device:d}=preview;
            p.draw(true);
            return {data:d.canvas.toDataURL().split(',')[1],err:d.g.getError()};
        });
        assert.equal(snap.err,0);
        fs.writeFileSync(path.join(out,tag+n+'.png'),Buffer.from(snap.data,'base64'));
    }
}
async function compare(tags){
    for(const n of frames){
        const ref=await sharp(path.join(out,tags[0]+n+'.png')).removeAlpha().raw().toBuffer();
        const errors=[];
        for(const t of tags.slice(1)){
            const img=await sharp(path.join(out,t+n+'.png')).removeAlpha().raw().toBuffer();
            assert(ref.length===img.length);
            if(transport)assert(ref.equals(img),'Different pixels for film frame '+n+' in '+t);
            let sum=0,count=0,peak=0,sq=0;
            for(let k=0;k<img.length;k++){
                const e=Math.abs(img[k]-ref[k]);sum+=e;sq+=e*e;
                if(e>1)count++;
                peak=Math.max(peak,e);
            }
            errors.push([+(sum/img.length).toFixed(3),+Math.sqrt(sq/img.length).toFixed(3),peak,Math.round(count/img.length*100)]);
        }
        console.log(n,JSON.stringify(errors));
    }
}
async function run(){
    const [op,...tags]=process.argv.slice(2).filter(v=>v!=='--transport'&&v!=='--portrait');
    if(op==='compare')return await compare(tags);
    const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||fallback,headless:true,
        args:['--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        for(const tag of tags){
            const errors=[],page=await open(browser,tag!=='atlasFull',errors);
            if(tag==='before'&&process.env.PLAYER_BEFORE)await page.route('**/player.js*',
                route=>route.fulfill({path:process.env.PLAYER_BEFORE,contentType:'text/javascript'}));
            await capture(page,tag);await page.close();
            assert(!errors.length,errors.join('\n'));
            console.log(tag,frames.length,'views');
        }
    }finally{await browser.close()}
}
run().catch(e=>{console.error(e);process.exitCode=1});
