// Observe decoded samples during real playback. Exercise each of the two
// JS film transports without WebGL, speakers or the flight-data downloads.
const {chromium}=require('playwright');
const {root,snapshot}=require('./site.cjs');
const assert=require('node:assert/strict');
const fallback=process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined;
async function test(browser,file){
    const page=await browser.newPage({viewport:{width:390,height:844},hasTouch:true});
    const requests=[],errors=[];
    page.setDefaultTimeout(45000);
    page.on('pageerror',e=>errors.push(e.message));
    page.on('request',r=>requests.push(new URL(r.url()).pathname));
    await page.addInitScript(file=>{
        const can=HTMLMediaElement.prototype.canPlayType;
        HTMLMediaElement.prototype.canPlayType=function(type){
            return /mpegurl/i.test(type)?'':can.call(this,type);
        };
        if(file)Object.defineProperty(window,'MediaSource',{value:null});
        const make=URL.createObjectURL.bind(URL);
        URL.createObjectURL=object=>{
            if(object instanceof Blob&&object.type==='video/mp4')window.kind='file';
            if(window.MediaSource&&object instanceof MediaSource)window.kind='stream';
            return make(object);
        };
    },file);
    await page.goto(new URL('?film=9.1',root).href);
    const video=page.locator('#movie'),mix=page.locator('#filmMix');
    const ready=()=>page.waitForFunction(()=>{
        const v=document.querySelector('#movie');
        return v.readyState>=2&&!v.seeking&&v.currentTime>=9;
    });
    await ready();
    assert.equal(await mix.inputValue(),'radio');
    assert(!requests.find(s=>s.endsWith('ambient.bin')||s.includes('/mic-')));
    await page.evaluate(async()=>{
        const ctx=new AudioContext();
        const v=document.querySelector('#movie');
        const input=ctx.createMediaElementSource(v),meter=ctx.createAnalyser();
        input.connect(meter);meter.fftSize=4096;
        const silent=ctx.createGain();
        silent.gain.value=0;meter.connect(silent);silent.connect(ctx.destination);
        await ctx.resume();
        window.measure=async time=>{
            v.playbackRate=1;
            v.currentTime=time;
            await v.play();
            const data=new Float32Array(meter.fftSize);
            let sum=0,n=0;
            while(v.currentTime<time+.82){
                if(v.currentTime>time+.14){
                    meter.getFloatTimeDomainData(data);
                    for(const sample of data){sum+=sample*sample;++n}
                }
                await new Promise(r=>setTimeout(r,23));
            }
            v.pause();
            return Math.sqrt(sum/n);
        };
    });
    const radio=await page.evaluate(()=>measure(9.11));
    const timing=await video.evaluate(v=>{v.playbackRate=1.25;return v.currentTime});
    await page.locator('#filmText').selectOption('1');
    await mix.selectOption('exterior');
    await ready();
    assert.equal(await page.evaluate(()=>kind),file?'file':'stream');
    let [paused,clock,rate]=await video.evaluate(v=>[v.paused,v.currentTime,v.playbackRate]);
    assert(paused&&Math.abs(clock-timing)<.042&&rate===1.25,[paused,clock,rate,timing]);
    assert.equal(await page.locator('#filmText').inputValue(),'1');
    const natural=await page.evaluate(()=>measure(9.11));
    assert(radio>natural*1.6&&natural>0,[radio,natural]);
    assert.equal(await page.locator('#filmQualityMenu').count(),0);
    assert.equal(await mix.inputValue(),'exterior');
    const ignition=await page.evaluate(()=>measure(17.82));
    assert(ignition>natural*2.2,[ignition,natural]);
    const duration=await video.evaluate(v=>v.duration);
    if(duration>119){
        const orbit=await page.evaluate(()=>measure(74.5));
        assert(orbit<.000001,orbit);
    }
    const held=await video.evaluate(v=>{v.currentTime=18.5;return v.currentTime});
    await ready();
    if(!file){
        for(const width of [320,355,360,375,390,430,834,568,667,844,1024]){
            const height=width===834?1194:width<490?805:330;
            await page.setViewportSize({width,height});
            const valid=await page.evaluate(()=>{
                const controls=['#closeFilm','.filmMark','.chapterJump','#soundMenu','#textMenu','#jump3D'];
                let previous=0;
                for(const id of controls){
                    const r=document.querySelector(id).getBoundingClientRect();
                    if(!r.width)continue;
                    if(r.left<previous-1||r.right>innerWidth+1)return [id,r.left,r.right,previous];
                    previous=r.right;
                }
                return true;
            });
            assert.equal(valid,true,JSON.stringify({width,valid}));
            if([320,390,844].includes(width))await snapshot(page,'film-sound-'+width);
        }
    }
    await video.evaluate(v=>v.play());
    await mix.selectOption('radio');
    await ready();
    await page.waitForFunction(held=>document.querySelector('#movie').currentTime>held+.15,held);
    await video.evaluate(v=>v.pause());
    assert.equal(await mix.inputValue(),'radio');
    assert.equal(await page.evaluate(()=>kind),file?'file':'stream');
    assert(!requests.some(p=>p.includes('/flight/')));
    assert.deepEqual(errors,[]);
    console.log(file?'Blob':'MSE','decoded levels at countdown with/without radio and at liftoff',
        [radio,natural,ignition].map(x=>x.toFixed(4)).join(' '),'clock and captions passed');
    await page.close();
}
async function main(){
    const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||fallback,headless:true,
        args:['--disable-webgl','--disable-gpu','--mute-audio','--autoplay-policy=no-user-gesture-required']});
    try{for(const file of [false,true])await test(browser,file)}
    finally{await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1});
