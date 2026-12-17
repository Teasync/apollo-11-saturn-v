// Continuous 1x playback on a portrait touch viewport. No readbacks,
// seeks, renderer calls, or sleeps are inserted into the timed run.
// This measures frame submission, not screen presentation or phone heat.
const {chromium}=require('playwright');
const {open,launch}=require('./site.cjs');
const path=require('node:path'),fs=require('node:fs'),assert=require('node:assert/strict');
const binary=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
const saver=process.argv.includes('--low'),out=process.env.SHOTS||require('node:os').tmpdir();
const observeLaunch=require('./continuous.js');
async function test(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--mute-audio','--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.on('console',m=>{if(m.text().startsWith('Tracking '))console.log(m.text())});
        const start=await launch(page);
        assert(start.mobile);
        await page.waitForFunction(()=>preview.player.idling);
        await page.evaluate(observeLaunch,saver);
        await page.locator('#play').tap();
        await page.waitForFunction(()=>preview.player.failed||run.finished&&preview.player.idling,null,
            {timeout:240000,polling:500});
        const data=await page.evaluate(()=>{
            const {player:p,device:d}=preview;
            if(p.failed||d.g.isContextLost()||d.g.getError()!==0||p.playing||d.motion||!p.idling||!run.finished)
                throw Error('Render fault or idle check failed');
            return {...run,finalSize:[d.w,d.h],requests:performance.getEntriesByType('resource')
                .filter(r=>r.name.includes('/flight/')).map(r=>[r.name.split('/').pop(),r.startTime,r.duration,r.decodedBodySize])};
        });
        const {log:rows,total,groups}=data;
        assert(!data.hidden&&groups.every(g=>g.count>1));
        const file=path.join(out,(process.env.RUN_NAME||'endurance')+(saver?'-low':'')+'.json');
        fs.writeFileSync(file,JSON.stringify(data));
        for(const row of groups)console.log(row.from,'to',row.to,'s',row.fps,'fps, intervals',row.intervals.join('/'),'ms, gaps',row.above75);
        console.log('Full run',JSON.stringify(total),'worker',data.hits,'of',data.hits+data.misses,'plume',data.copies,'staging',data.stage);
        assert(data.waves>0&&data.copies>0&&data.stage>0&&data.hits>0);
        assert.deepEqual(data.finalSize,[start.w,start.h]);
        assert(!errors.length,errors.join('\n'));
        assert(rows.every((row,i)=>i===0||row[0]>=rows[i-1][0]));
        assert(total.fps<=(saver?20.5:30.5));
        if(saver)assert(rows.every(r=>r[4]*r[5]<345000));
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
