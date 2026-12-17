// Test actual movie playback and the clock/camera handoff. Use the
// loopback server started for the web preview. Optionally force the Blob
// fallback for devices without segmented playback support.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {root,open,snapshot}=require('./site.cjs');
const {at,view,frames,fps}=require('../tools/film/sequence.cjs');
const fs=require('node:fs');
const mac=process.platform==='darwin';
const fallback=mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined;
const all=process.argv.includes('--full'),single=process.argv.includes('--file');
async function test(){
    const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||fallback,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    const errors=[];
    try{
        const page=await open(browser,true,errors);
        const requests=[];
        page.setDefaultTimeout(10000);
        page.on('request',q=>requests.push(q.url()));
        page.on('console',m=>{if(m.type()==='warning')console.log('Warning',m.text().slice(0,195))});
        await page.addInitScript(({file,stream})=>{
            if(location.pathname.endsWith('/flight.html'))history.replaceState(null,'',location.href+'&test');
            if(file||stream){
                const play=HTMLMediaElement.prototype.canPlayType;
                HTMLMediaElement.prototype.canPlayType=function(mime){
                    return /mpegurl/i.test(mime)?'':play.call(this,mime);
                };
            }
            if(file)Object.defineProperty(window,'MediaSource',{value:null});
            window.filmTest={mode:'native',requests:0,held:false,released:false,clock:0};
            const proto=HTMLVideoElement.prototype,observe=proto.requestVideoFrameCallback;
            if(observe)proto.requestVideoFrameCallback=function(fn){
                if(this.id==='movie')filmTest.clock++;
                return observe.call(this,fn);
            };
            const create=URL.createObjectURL.bind(URL);
            URL.createObjectURL=obj=>{
                if(obj instanceof Blob&&obj.type==='video/mp4')filmTest.mode='file';
                if(window.MediaSource&&obj instanceof MediaSource)filmTest.mode='stream';
                return create(obj);
            };
            if(stream){
                // Same-length damage, a mid-fragment disconnection, then
                // an indefinitely stuck speculative fetch while seeking.
                const get=window.fetch.bind(window);
                window.fetch=async(input,init)=>{
                    if(String(input).endsWith('/part-000.mp4')&&++filmTest.requests<=2){
                        const data=new Uint8Array(await (await get(input,init)).arrayBuffer());
                        data[512]^=127;
                        return new Response(filmTest.requests===1?data:data.slice(0,-47));
                    }
                    if(String(input).endsWith('/part-001.mp4')&&!filmTest.held){
                        filmTest.held=true;
                        return await new Promise((_,reject)=>{
                            init.signal.addEventListener('abort',()=>{
                                filmTest.released=true;
                                reject(init.signal.reason);
                            },{once:true});
                        });
                    }
                    return get(input,init);
                };
            }
        },{file:single,stream:process.argv.includes('--stream')});
        await page.goto(root.href);
        assert(!requests.some(q=>q.includes('/flight/')||q.includes('/movie-')));
        await page.evaluate(()=>document.fonts.ready);
        for(const [width,height] of [[390,844],[320,568],[375,667],[844,390],[568,320],[1440,900]]){
            await page.setViewportSize({width,height});
            await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
            const stats=await page.evaluate(()=>{
                const a=document.querySelector('.actions');
                return [a.scrollWidth,a.offsetWidth,...[...a.children].map(c=>c.scrollWidth-c.clientWidth)];
            });
            console.log('Actions',width,stats);
            await snapshot(page,'watch-'+width);
        }
        await page.setViewportSize({width:390,height:844});
        await page.locator('#playFilm').tap();
        const read=()=>page.evaluate(()=>{
            const v=document.querySelector('#movie'),b=v.buffered;
            const frame=Number(new URL(document.querySelector('#phone3D').href).searchParams.get('frame'));
            return {mode:v.src.split(':')[0],duration:v.duration,elapsed:v.currentTime,ready:v.readyState,network:v.networkState,
                frame,paused:v.paused,ended:v.ended,error:v.error?.message,w:v.videoWidth,h:v.videoHeight,
                buffer:Array.from({length:b.length},(_,i)=>[b.start(i),b.end(i)]),
                tracks:[...v.textTracks].map(t=>[t.mode,t.cues?.length]),title:document.querySelector('#cutTitle').textContent};
        });
        try{
            await page.waitForFunction(()=>document.querySelector('#movie').currentTime>.24);
        }catch(e){
            console.log(await read(),requests.slice(-6));throw e;
        }
        const info=await read();
        console.log('Playing',info);
        if(single||process.argv.includes('--stream')){
            assert.equal(info.mode,'blob');
            assert.equal(await page.evaluate(()=>filmTest.mode),single?'file':'stream');
        }
        assert(info.w>=1280&&info.h>=720);assert(!info.paused);
        if(all)assert(Math.abs(info.duration-120)<.05);
        if(await page.evaluate(()=>!!HTMLVideoElement.prototype.requestVideoFrameCallback)){
            await page.waitForFunction(()=>filmTest.clock>=3);
            await page.setViewportSize({width:844,height:390});
            const [time,count]=await page.evaluate(()=>[document.querySelector('#movie').currentTime,filmTest.clock]);
            await page.waitForFunction(t=>document.querySelector('#movie').currentTime>t+.54,time);
            const observed=await page.evaluate(()=>filmTest.clock);
            assert(observed<=count+1,'Landscape still scheduling live clock');
            await page.setViewportSize({width:390,height:844});
            await page.waitForFunction(c=>filmTest.clock>=c+3,observed);
            console.log('Landscape video bypasses the clock until portrait resumes');
        }
        await page.locator('#movie').evaluate(v=>v.pause());
        if(process.argv.includes('--stream')){
            await page.waitForFunction(()=>filmTest.held);
            await page.locator('#movie').evaluate(v=>v.currentTime=Math.min(v.duration-1,20));
            await page.waitForFunction(()=>filmTest.released&&!document.querySelector('#movie').seeking);
            const status=await page.evaluate(()=>filmTest);
            assert.equal(status.mode,'stream');assert.equal(status.requests,3);
            assert.ok((await read()).elapsed>=19);
            console.log('Recovered from two bad fragments and released stale request on seek',status);
            await page.locator('#movie').evaluate(v=>v.currentTime=.5);
            await page.waitForFunction(()=>!document.querySelector('#movie').seeking);
        }
        await page.locator('#filmText').selectOption('0');
        await page.waitForFunction(()=>document.querySelector('#movie').textTracks[0].cues?.length);
        await snapshot(page,'watch-film');
        assert(!requests.some(q=>q.includes('/flight/')));
        const chapterCount=await page.locator('.part').count();
        assert(chapterCount>=2);
        await page.locator('.part').last().tap();
        await page.waitForFunction(()=>document.querySelector('#movie').currentTime>11.6);
        await page.locator('#movie').evaluate(v=>v.pause());
        await page.locator('#filmText').selectOption('1');
        await page.waitForFunction(()=>document.querySelector('#movie').textTracks[1].cues?.length);
        await page.setViewportSize({width:844,height:390});
        await snapshot(page,'watch-rotation');
        const checks=all?[274,276,347,407,501,526,678,754,927,1217,1311,1984,2050,2345,2760,2879,0,1356,1362,1152,958,1287,346]:[346,0,440,211,347,275,276,346];
        for(const n of checks){
            await page.locator('#movie').evaluate((v,f)=>new Promise(resolve=>{
                v.addEventListener('seeked',resolve,{once:true});
                v.currentTime=(f+.5)/24;
            }),n);
            await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
            const x=await read();
            if(x.frame!==n)console.log('Mismatch',n,x);
            assert.equal(x.frame,n);
            if(single||process.argv.includes('--stream')){
                assert.equal(await page.evaluate(()=>filmTest.mode),single?'file':'stream');
            }
            assert(!x.error&&x.tracks[1][0]==='showing');
        }
        console.log('Exact seeks',checks.length);
        assert.equal(await page.locator('#filmQualityMenu').count(),0);
        assert(!requests.some(u=>/saver\.m3u8|part-save-/.test(u)));
        await page.setViewportSize({width:390,height:844});
        await snapshot(page,'watch-ignition');
        if(!single){
            await page.locator('#phone3D').tap();
            await page.waitForFunction(()=>!!window.preview,null,{timeout:60000});
            console.log('Entered',page.url());
            const pose=await page.evaluate(()=>{
                const p=preview.player;
                return {met:p.time,mode:p.mode,focus:p.focus,controls:[...p.c.slice(7,13)],failed:!!p.failed};
            });
            assert.deepEqual(pose,{met:view(346)[0],mode:at(346).mode,focus:at(346).focus,controls:view(346).slice(7,13),failed:false});
            assert.equal(await page.locator('#brand').getAttribute('aria-label'),'Return to film');
            await snapshot(page,'film-return');
            if(process.argv.includes('--stream'))await page.locator('#brand').tap();
            else await page.goBack();
            try{
                await page.waitForFunction(()=>document.querySelector('#theater').open&&document.querySelector('#movie').readyState>=2,null,{timeout:18000});
            }catch(e){
                console.log('Problem on return',page.url(),await read(),requests.slice(-9),
                    await page.locator('#theater').evaluate(n=>[n.open,document.querySelector('#filmProblem').hidden]));
                throw e;
            }
            const returned=await read();
            console.log('Handoff, return',pose.met,returned.elapsed);
            assert(Math.abs(returned.elapsed-346.5/24)<1);
        }
        await page.locator('#closeFilm').tap();
        assert(!await page.locator('#theater').isVisible());
        await page.waitForURL(root.href);
        await page.locator('#playFilm').tap();
        await page.waitForFunction(()=>document.querySelector('#movie').currentTime>.1);
        await page.goBack();
        await page.waitForFunction(()=>!document.querySelector('#theater').open);
        assert(!errors.length,errors.join('\n'));
        console.log('Stream, captions, chapters, reopen and history all passed.');
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
