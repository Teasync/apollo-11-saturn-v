// Exercise touch, real pointer capture, event seeking and WebGL state
// from an emulated phone browser. Does not require physical input.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {root,open,launch,layout,snapshot}=require('./site.cjs');
const mac=process.platform==='darwin';
const fallback=mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined;

async function test(){
    const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||fallback,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(12000);
        const input=await page.context().newCDPSession(page);
        const touch=(type,points)=>input.send('Input.dispatchTouchEvent',{type,touchPoints:points.map(([x,y],id)=>({x,y,id:id+1}))});
        const tap=async sel=>{await page.locator(sel).tap();await settle()};
        const settle=async()=>{await page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(()=>r()))));
            await page.waitForFunction(()=>!preview.player.awaitingAir)};
        const state=()=>page.evaluate(()=>{
            const {player:p,device:d}=preview;
            return {mode:p.mode,current:p.presets[p.mode],time:p.time,rate:p.rate,direction:p.direction,
                playing:p.playing,muted:p.audio.muted,ac:p.audio.ac?.state,focus:p.focus,directed:p.directed,
                hud:!document.querySelector('#hud').hidden,menu:p.menu,camera:[...p.c.slice(7,12)],
                captures:p.pointers.size,error:d.g.getError(),failed:p.failed};
        });
        async function goto(t){
            await tap('#met');await page.locator('#goInput').fill(String(t));
            await tap('.goForm button');
            const x=await state();assert(Math.abs(x.time-t)<.001,JSON.stringify(x));
        }
        async function swipe(a,b,moves=5){
            await touch('touchStart',a);
            for(let i=1;i<=moves;i++)await touch('touchMove',a.map(([x,y],j)=>[
                x+(b[j][0]-x)*i/moves,y+(b[j][1]-y)*i/moves]));
            await touch('touchEnd',[]);
            await settle();
        }
        async function menu(name){
            await page.locator('#menu').evaluate(n=>Promise.all(n.getAnimations().map(a=>a.finished)));
            const box=await page.locator('#menu').boundingBox();
            const d=page.viewportSize();
            assert(box&&box.x>=-1&&box.y>=-1&&box.x+box.width<=d.width+1&&box.y+box.height<=d.height+1,
                  JSON.stringify({name,box,d}));
            const report=await page.evaluate(()=>{
                const el=document.querySelector('#menuContent');
                return [...el.querySelectorAll('.item,.option,.goForm,select,button')].filter(n=>n.scrollWidth>n.clientWidth+2)
                    .map(n=>n.innerText.slice(0,26));
            });
            if(report.length)console.log('Text overflow',name,report);
            await snapshot(page,'sheet-'+name);
        }
        const device=await launch(page);
        assert(device.mobile);
        let p=await state();
        assert.deepEqual(p.camera,[0,0,1,0,0]);assert(!p.failed);
        await swipe([[124,414]],[[266,378]],7);
        p=await state();assert(Math.abs(p.camera[0])>.5&&p.captures===0);
        await swipe([[122,355],[185,355]],[[80,306],[239,306]]);
        p=await state();assert(p.camera[2]<.6&&Math.abs(p.camera[4])>.01&&p.captures===0);
        console.log('Orbit, pinch and pan',p.camera.map(x=>+x.toFixed(2)));
        await tap('#home');assert.equal((await state()).camera[2],1);
        await tap('#hide');assert(!(await state()).hud);
        await page.touchscreen.tap(161,356);assert((await state()).hud);
        await tap('#stats');assert(!await page.locator('#flight').isVisible());await tap('#stats');
        await tap('[data-mode="0"]');await tap('#preset');
        await menu('ground');
        await tap('#menuContent [data-value="7"]');
        assert.equal((await state()).current,7);
        await swipe([[201,211]],[[289,251]]);
        assert(Math.abs((await state()).camera[0])>.001);
        await tap('#home');
        await goto(5.41);await snapshot(page,'phone-lagoon');
        await tap('[data-mode="1"]');await tap('#preset');
        await menu('flyby');
        await tap('#menuContent [data-value="8"]');
        p=await state();assert(p.current===8&&Math.abs(p.time-82)<.001&&p.rate===.25);
        await tap('[data-mode="2"]');
        console.log('Ground, free aim, MET input, flyby at Max Q');
        await tap('#events');
        await menu('chapters');
        const before=await page.locator('#menuContent').evaluate(n=>n.scrollTop);
        await swipe([[230,597]],[[230,252]],8);
        // A fling can keep moving after pointerup. A real tap during that
        // time stops inertia and Playwright retries it. Test selection
        // with a single tap at a stationary target.
        const after=await page.locator('#menuContent').evaluate(n=>new Promise(done=>{
            let at=n.scrollTop,steps=0;
            function frame(){
                steps=at===n.scrollTop?steps+1:0;
                at=n.scrollTop;
                if(steps>=5)done(at);
                else requestAnimationFrame(frame);
            }
            requestAnimationFrame(frame);
        }));
        assert(Math.abs(before-after)>20,'Menu did not scroll');
        await tap('#menuContent .item:has-text("First-stage separation")');
        p=await state();assert(Math.abs(p.time-162.3)<1,JSON.stringify(p));
        await tap('#focus');await menu('targets');
        await tap('#menuContent [data-value="1"]');
        p=await state();assert.equal(p.focus,1);
        await goto(166.25);await snapshot(page,'phone-stage');
        await tap('#focus');await tap('#menuContent [data-value="0"]');
        console.log('Touch scroll, jump and follow S-IC');
        await tap('#rate');await menu('speed');
        await tap('#menuContent [data-value="2"]');
        assert.equal((await state()).rate,2);
        await tap('#play');
        await page.waitForFunction(()=>preview.player.time>166.8);
        p=await state();assert(p.playing&&p.ac==='running',JSON.stringify(p));
        await tap('#play');p=await state();assert(!p.playing);
        await tap('#reverse');
        await page.waitForFunction(t=>preview.player.time<t-.2,p.time);
        await tap('#play');p=await state();assert(!p.playing&&p.direction===-1);
        await tap('#sound');assert((await state()).muted);
        console.log('Audio, playback, reverse and mute');
        const b=await page.locator('#rail').boundingBox();
        const x=b.x+Math.round(b.width*.6),y=b.y+18;
        await touch('touchStart',[[x,y]]);await settle();
        const start=(await state()).time;
        await touch('touchMove',[[x,y-139]]);
        await touch('touchMove',[[x+60,y-139]]);
        await touch('touchEnd',[]);await settle();
        const fine=(await state()).time;
        assert(Math.abs(fine-start-.3)<.006,JSON.stringify({start,fine}));
        console.log('Fine scrub',+(fine-start).toFixed(3),'s');
        await swipe([[b.x+25,b.y+16]],[[b.x+.91*b.width,b.y+16]],7);
        p=await state();assert(p.time>4000&&!p.playing);
        await tap('#prev');
        assert((await state()).time<p.time);
        await tap('#ahead');
        await tap('#options');await menu('options');
        assert.equal(await page.locator('#quality').inputValue(),'auto');
        await page.locator('#lowPower').check();
        assert(await page.evaluate(()=>preview.player.pacing.saver));
        await tap('#closeMenu');await tap('#options');
        assert(await page.locator('#lowPower').isChecked());
        await page.locator('#lowPower').uncheck();
        await page.locator('#quality').selectOption('high');
        await tap('#closeMenu');
        console.log('Seek, event stepping and quality selection');
        await tap('#highlights');assert((await state()).directed);
        await tap('#play');
        assert(!(await state()).playing);
        await swipe([[140,257]],[[165,271]]);
        assert(!(await state()).directed);
        await goto(15427.7);
        await page.waitForFunction(()=>{const s=preview.player.still;return s&&s.i===s.n},null,{timeout:45000});
        await snapshot(page,'phone-extract');
        await page.setViewportSize({width:844,height:390});await settle();
        await snapshot(page,'phone-extract-landscape');
        await tap('#events');await menu('wide-events');await tap('#closeMenu');
        p=await state();
        assert(!p.failed&&!p.error&&p.captures===0,JSON.stringify(p));
        assert(!errors.length,errors.join('\n'));
        console.log('Highlights, manual control, final extraction, paused exposure, rotation');
        await page.goto(new URL('flight.html?test&frame=346',root).href);
        await page.waitForFunction(()=>!!window.preview,null,{timeout:80000});
        const imported=await state();
        const api=require('../tools/film/sequence.cjs');
        const shot=api.view(346);
        assert.equal(imported.time,shot[0]);
        assert.deepEqual(imported.camera,shot.slice(7,12));
        await snapshot(page,'phone-enter-ignition');
        await tap('#home');assert.deepEqual((await state()).camera,[0,0,1,0,0]);
        assert(!errors.length,errors.join('\n'));
        console.log('Frame 346, original lens position and reset verified');
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
