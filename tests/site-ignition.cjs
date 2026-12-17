// Resume immediately after the new image is ready. Do not wait for the
// worker or omit renders shorter than the timer's measurement resolution.
const assert=require('node:assert/strict'),{chromium}=require('playwright');
const {open,launch}=require('./site.cjs');
const binary=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
async function test(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--mute-audio','--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        const start=await launch(page);
        assert(start.mobile);
        await page.waitForFunction(()=>preview.player.idling);
        await page.evaluate(()=>{
            const {device:d,player:p}=preview,draw=d.render;
            p.setPlayback(false);p.audio.muted=true;
            window.ticks=[];
            d.render=function(...args){
                if(p.playing)ticks.push(performance.now());
                return draw.apply(this,args);
            };
        });
        let hits=0,misses=0;
        for(const t of [-3.35,-6.4,-3.35,.24,2.29,5.34,-2.74]){
            await page.evaluate(t=>{
                const p=preview.player;
                p.scrubbing=true;p.seek(t);p.draw();
            },t);
            await page.waitForFunction(()=>!preview.player.needsRender&&!preview.player.awaitingAir);
            const initial=await page.evaluate(()=>{
                const {player:p,device:{padAhead:q}}=preview;
                ticks.length=0;
                const before=[q.hits,q.misses];
                p.scrubbing=false;p.setPlayback(true);
                return before;
            });
            await page.waitForFunction(end=>preview.player.time>end,Math.max(.21,t+2.27));
            const [made,lost,times]=await page.evaluate(([a,b])=>{
                const {player:p,device:{padAhead:q}}=preview;
                p.setPlayback(false);
                if(p.failed||q.failed)throw Error('Decoder failed on jump');
                return [q.hits-a,q.misses-b,ticks];
            },initial);
            assert(times.length>1&&made+lost>0);
            hits+=made;misses+=lost;
            const intervals=times.slice(1).map((x,i)=>x-times[i]).sort((a,b)=>a-b);
            const fps=1000*intervals.length/(times.at(-1)-times[0]);
            console.log(t,'s',made,'of',made+lost,'ready',fps.toFixed(2),'fps, p95/max',
                intervals[Math.floor((intervals.length-1)*.95)].toFixed(1),intervals.at(-1).toFixed(1),'ms');
        }
        console.log(hits,'ready on demand,',misses,'synchronous decodes');
        assert(hits>0);
        assert(!errors.length,errors.join('\n'));
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
