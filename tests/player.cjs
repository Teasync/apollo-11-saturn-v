// Exercise the actual player controls, pointer interactions, and audio graph.
const assert=require('node:assert/strict');
require('./browser.cjs')(async page=>{
    page.setDefaultTimeout(5000);
    const wait=()=>page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))));
    async function click(selector){await page.locator(selector).click();await wait()}
    async function key(k){await page.keyboard.press(k);await wait()}
    const ui=()=>page.evaluate(()=>{
        const p=preview.player;
        return {mode:p.mode,focus:p.focus,preset:p.presets[p.mode],menu:p.menu,t:p.time,playing:p.playing,
            dir:p.direction,speed:p.rate,ctrl:Array.from(p.c),telemetry:p.telemetry,quality:p.quality,
            state:Array.from(p.state),visible:!document.getElementById('hud').hidden};
    });
    async function go(str){
        await key('g');await page.locator('#goInput').fill(String(str));await key('Enter');
    }
    async function drag(a,b,c,d,steps=6){
        await page.mouse.move(a,b);await page.mouse.down();
        await page.mouse.move(c,d,{steps});await page.mouse.up();await wait();
    }
    const select=async(menu,value)=>{
        await click('#'+menu);await click('#menuContent [data-value="'+value+'"]');
    };
    const current=await ui();
    assert.equal(current.t,-20);assert.equal(current.mode,2);assert.ok(!current.playing);
    assert.equal(await page.evaluate(()=>performance.getEntriesByType('resource').filter(r=>/^https?:/.test(r.name)).length),0);
    const v=page.viewportSize(),x=v.width/2,y=v.height/2;
    await drag(x,y,x+122,y+48);assert.ok(Math.abs((await ui()).ctrl[7])>.1);
    await page.mouse.wheel(0,-267);await wait();assert.ok((await ui()).ctrl[9]<1);
    await page.keyboard.down('Shift');await drag(x,y,x-18,y+77);await page.keyboard.up('Shift');
    assert.ok(Math.abs((await ui()).ctrl[11])>.018);
    await key('r');assert.deepEqual((await ui()).ctrl.slice(7,12),[0,0,1,0,0]);
    await key('h');assert.ok(!(await ui()).visible);
    await page.mouse.click(x,y);await wait();assert.ok((await ui()).visible);
    await key('t');assert.ok(!(await ui()).telemetry);await click('#stats');assert.ok((await ui()).telemetry);
    await click('#events');await page.locator('#menuContent .item').filter({hasText:'First-stage separation'}).click();
    await wait();assert.equal((await ui()).t,162.3);
    await key(']');assert.equal((await ui()).t,164);await key('[');assert.equal((await ui()).t,162.3);
    await key('.');assert.ok(Math.abs((await ui()).t-162.3-1/30)<1.e-7);
    await key(',');assert.ok(Math.abs((await ui()).t-162.3)<1.e-7);
    await select('focus',1);await go('00:02:50.2');
    let state=await ui();
    assert.equal(state.focus,1);assert.equal(state.t,170.2);assert.equal(state.state[4],1);
    await click('#focus');await click('label:has(#departure)');await key('Escape');assert.equal((await ui()).ctrl[23],0);
    await go(900);
    assert.equal((await ui()).focus,0);
    await select('focus',2);assert.equal((await ui()).focus,2);
    await go(2000);await select('focus',2);assert.ok((await ui()).t<549);
    await select('focus',0);
    await go(-18.5);await key('1');await select('preset',6);
    state=await ui();assert.ok(state.mode===0&&state.preset===6&&state.ctrl[5]===6);
    assert.ok(state.state[11]>910&&state.state[11]<930,'East camera distance');
    await select('preset',2);
    state=await ui();assert.ok(state.mode===0&&state.preset===2&&state.state[11]>5500);
    await drag(x,y,x+102,y-54);
    const view=()=>page.evaluate(()=>Array.from(preview.device.frame.slice(8,11)));
    const before=await view();
    await click('#preset');await click('label:has(#lock)');await key('Escape');
    const after=await view();
    assert.ok(Math.hypot(...before.map((a,i)=>a-after[i]))<.00002,'tripod loses angle');
    const lens=(await ui()).state[9];
    await go(82);assert.ok(Math.abs((await ui()).state[9]-lens)<1.e-8,'tripod loses zoom');
    await go(709.33);assert.equal((await ui()).mode,2);
    await key('1');assert.ok(await page.locator('#horizon').isVisible());
    await click('#horizon');assert.equal((await ui()).mode,2);
    for(const [title,t] of [['Orbital sunset',2603],['Orbital sunrise',4861],['Sunrise during TLI',10111]]){
        await click('#events');await page.locator('#menuContent .item').filter({hasText:title}).click();
        await wait();state=await ui();
        assert.equal(state.t,t);assert.equal(state.mode,2);assert.equal(state.focus,0);
        const pointing=await page.evaluate(()=>{
            const f=preview.device.frame;return f[8]*f[16]+f[9]*f[17]+f[10]*f[18];
        });
        assert.ok(pointing>.923,'not aimed near the Sun during '+title);
    }
    await key(']');assert.deepEqual((await ui()).ctrl.slice(7,12),[0,0,1,0,0]);
    await key('2');await select('preset',8);
    state=await ui();assert.equal(state.mode,1);assert.equal(state.ctrl[12],83);assert.equal(state.speed,.25);
    await key('3');
    const rail=await page.locator('#rail').boundingBox(),yy=rail.y+rail.height/2;
    await drag(rail.x+rail.width*.261,yy,rail.x+rail.width*.846,yy,8);
    state=await ui();assert.ok(state.t>11800&&state.t<12243.1,'scrub failed');
    await select('rate',60);await key('Space');await page.waitForTimeout(225);await key('Space');
    const ff=await ui();assert.ok(ff.t>state.t+8&&!ff.playing);
    await key('j');await page.waitForTimeout(173);await key('k');assert.ok((await ui()).t<ff.t-5);
    await key('l');await key('k');
    await select('rate',1);await go(-5.5);await click('#play');
    await page.waitForFunction(()=>preview.player.audio.voice&&preview.player.audio.radio&&preview.player.audio.main);
    const monitor=async()=>page.evaluate(async()=>{
        const a=preview.player.audio;
        const analyser=a.ac.createAnalyser();
        analyser.fftSize=8192;
        a.master.connect(analyser);
        await new Promise(r=>setTimeout(r,298));
        const b=new Float32Array(analyser.fftSize);
        analyser.getFloatTimeDomainData(b);
        a.master.disconnect(analyser);
        return {rms:Math.sqrt(b.reduce((s,v)=>s+v*v,0)/b.length),radio:!!a.radio,ctx:a.ac.state};
    });
    const sound=await monitor();assert.ok(sound.rms>.0001&&sound.radio&&sound.ctx==='running','no audio');
    await key('m');assert.ok((await monitor()).rms<.0001);
    await key('m');await go(709.33);
    await page.waitForTimeout(456);
    const quiet=await monitor();assert.ok(!quiet.radio&&quiet.rms<.0001,'audio leaked to orbit');
    await key('k');
    console.log('Audio RMS',sound.rms.toPrecision(3),'in vacuum',quiet.rms.toPrecision(3));
    await key('End');assert.equal((await ui()).t,15543);
    await click('#play');assert.ok((await ui()).t<0);await key('k');
    await key('Home');assert.equal((await ui()).t,-60);
    await click('#options');
    await page.selectOption('#quality','fast');await key('Escape');assert.equal((await ui()).quality,'fast');
    await page.setViewportSize({width:390,height:844});await wait();
    await click('#events');await page.locator('#menuContent .item').filter({hasText:'Lunar module extraction'}).click();await wait();
    assert.equal((await ui()).t,15419.1);
    await select('focus',7);assert.equal((await ui()).focus,7);
    await page.setViewportSize({width:844,height:390});await wait();
    await click('[data-mode="1"]');await select('preset',6);
    assert.equal((await ui()).ctrl[12],20);
    assert.ok(!await page.evaluate(()=>preview.player.failed||preview.device.g.getError()));
    console.log('Player, mission events, camera modes, telemetry, audio, offline assets and responsive controls passed.');
});
