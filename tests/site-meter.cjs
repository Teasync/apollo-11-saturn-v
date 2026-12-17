// Check the optional performance readout without a graphics driver (--timing),
// or use the local flight page to exercise real device and worker counters.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
function timing(){
    const src=fs.readFileSync(path.join(__dirname,'../tools/site/meter.js'),'utf8');
    const elements=new Map(),attrs=new Map();
    function node(key){
        if(!elements.has(key))elements.set(key,{
            id:key,setAttribute:(n,v)=>attrs.set(key+n,v),removeAttribute:n=>attrs.delete(key+n),
            after(){},querySelector:node,
        });
        return elements.get(key);
    }
    let t=0;
    const doc={createElement:node,addEventListener(){},hidden:false};
    const d={w:390,h:844,ctrl:[5],parcels:{renders:0},padAhead:{hits:0}};
    const p={gpu:d,draw:()=>42,pacing:{},playing:false,time:5,telemetry:true,quality:'auto'};
    const attach=new Function('document','window','performance','$',src+'\nreturn attachMeter;');
    attach(doc,doc,{now:()=>t},node)(p);
    assert.equal(p.draw(),42);
    const value=key=>node('.pace'+key).textContent;
    assert.equal(value('Rate'),'Paused');
    function play(hz,n){
        p.playing=true;
        for(let i=0;i<n;i++){t+=1000/hz;p.draw()}
    }
    d.padAhead.hits++;
    play(30,18);
    assert.equal(value('Pass'),'Steam worker');
    assert.equal(value('Rate'),'30.0 fps');
    play(30,67);
    p.time=d.ctrl[0]=117;
    d.parcels.renders++;
    play(30,9);
    assert.equal(value('Pass'),'GPU plume');
    d.stageFieldTime=d.ctrl[0]=p.time=162.6;
    d.stageRaster=true;play(30,9);
    assert.equal(value('Pass'),'GPU staging');
    d.stageRaster=false;play(30,9);
    assert.equal(value('Pass'),'CPU staging');
    d.stageFieldTime=null;
    d.waveRaster=true;d.waveTime=d.ctrl[0]=p.time=22;play(30,9);
    assert.equal(value('Pass'),'GPU water');
    d.waveRaster=false;
    p.awaitingAir=true;p.draw();t+=3200;p.awaitingAir=false;
    p.pacing.saver=true;play(20,68);
    assert.equal(value('Rate'),'20.0 fps');
    t+=200;play(20,2);
    assert(parseFloat(value('Rate'))<19);
    assert(!/NaN/.test(attrs.get('.paceTraced')));
    p.playing=false;p.draw();
    assert.equal(value('Rate'),'Paused');
    assert(!attrs.has('.paceTraced'));
    console.log('Frame rates, worker and GPU counters, stalls and pause passed');
}
async function browser(){
    const {chromium}=require('playwright');
    const {root,open,snapshot}=require('./site.cjs');
    const mac=process.platform==='darwin';
    const binary=process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
    const b=await chromium.launch({executablePath:binary,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(b,true,errors);
        page.setDefaultTimeout(65000);
        const enter=async frame=>{
            await page.goto(new URL('flight.html?test&meter&frame='+frame,root).href);
            await page.waitForFunction(()=>window.preview&&preview.player.idling&&!preview.player.awaitingAir);
            assert.equal(await page.locator('.paceRate').textContent(),'Paused');
        };
        const tap=id=>page.locator('#'+id).tap();
        const seeing=msg=>page.waitForFunction(text=>document.querySelector('.pacePass').textContent===text&&
            parseFloat(document.querySelector('.paceRate').textContent)>0&&
            document.querySelector('.paceTrace').getAttribute('d')?.length>30,msg);
        await enter(1096);
        await tap('play');
        await seeing('GPU plume');
        await snapshot(page,'meter-plume');
        await tap('stats');assert(!await page.locator('#pace').isVisible());await tap('stats');
        await tap('options');
        assert(!await page.locator('#pace').isVisible());
        await page.locator('#lowPower').check();
        await tap('closeMenu');
        await page.setViewportSize({width:844,height:390});
        await seeing('GPU plume');
        await page.waitForFunction(()=>parseFloat(document.querySelector('.paceRate').textContent)<21);
        await snapshot(page,'meter-landscape');
        await tap('play');
        await page.setViewportSize({width:375,height:667});
        await enter(114);
        await tap('play');
        await seeing('GPU water');
        await snapshot(page,'meter-water');
        await enter(1290);
        await tap('play');
        await seeing('GPU staging');
        await snapshot(page,'meter-stage');
        await enter(411);
        await tap('play');
        await seeing('Steam worker');
        await snapshot(page,'meter-smoke');
        await tap('play');
        await page.waitForFunction(()=>preview.player.idling);
        assert.equal(await page.locator('.paceRate').textContent(),'Paused');
        assert(!errors.length,errors.join('\n'));
        console.log('Live plume, staging, steam, water, rotation, Low power, hidden and paused meter passed');
    }finally{await b.close()}
}
timing();
if(!process.argv.includes('--timing'))browser().catch(e=>{console.error(e);process.exitCode=1});
