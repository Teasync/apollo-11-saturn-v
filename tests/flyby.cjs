const assert=require('node:assert/strict'),path=require('node:path');
require('./browser.cjs')(async(page,out)=>{
    const click=selector=>page.locator(selector).click({timeout:4800});
    const wait=()=>page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))));
    const capture=async file=>{
        await wait();
        await page.waitForTimeout(280);
        if(process.env.SHOTS)await page.screenshot({path:path.join(out,'station'+file+'.png')});
    };
    await page.keyboard.press('2');
    for(const h of [.05,.475,7.8,22.324,66.7,187.4,191]){
        await click('#preset');
        if(h===.05)await capture('Menu');
        const input=page.locator('#altitudeInput');
        await input.fill(String(h));await input.press('Enter');
        await page.waitForTimeout(350);
        const q=await page.evaluate(()=>{
            const p=preview.player;
            const t=p.c[12];
            const a=Array.from(p.state.slice(29,32));
            p.seek(t);p.draw();
            const b=Array.from(p.state.slice(29,32));
            return {t,camera:p.c[5],diff:Math.hypot(...a.map((v,i)=>v-b[i])),h:p.state[0],r:p.state[7],err:p.gpu.g.getError()};
        });
        assert.equal(q.err,0);
        assert.equal(q.camera,6);assert(q.diff<1.e-7,'camera must be fixed');
        assert(Math.abs(q.h-h*1000)<.0001);
        console.log(h+' km at MET',q.t.toFixed(4),'s, fixed camera distance',q.r.toFixed(1)+' m');
        await capture(h);
    }
    await page.setViewportSize({width:375,height:755});await wait();
    await click('#preset');await capture('Mobile');
    const input=page.locator('#altitudeInput');
    await input.fill('4.75');await input.press('Enter');
    await capture('MobileShot');
    assert.equal(await page.textContent('#viewName'),'4.75 km flyby');
});
