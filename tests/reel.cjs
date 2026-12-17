const assert=require('node:assert/strict');
const path=require('node:path');
const fs=require('node:fs');
require('./browser.cjs')(async(page,out)=>{
    const samples=(process.argv[2]||'.5').split(',').map(Number);
    const list=await page.evaluate(()=>{
        const p=preview.player;
        p.toggleReel();p.setPlayback(false);
        return cuts.map(({t,duration,scale},i)=>({i,t,dt:duration*scale}));
    });
    console.log('Highlight shots',list.length);
    for(const {i,t,dt} of list){
        if(process.env.CUTS&&!JSON.parse(process.env.CUTS).includes(i))continue;
        for(const u of samples){
            const data=await page.evaluate(({i,t,dt,u})=>{
                const p=preview.player;
                const a=t+dt*u;
                const start=reelAdvance(a,-u*dt/cuts[i].scale);
                const b=reelAdvance(a,.0235),back=reelAdvance(b,-.0235);
                if(Math.abs(t-start)>.00001||Math.abs(a-back)>.00001)throw new Error('highlight clock at '+t);
                p.time=a;
                p.applyShot();p.draw();
                if(p.lastCut!==cuts[i]||p.state[18]||p.gpu.g.getError())throw new Error('shot '+i+' obscured');
                const canvas=document.createElement('canvas');canvas.width=448;canvas.height=280;
                canvas.getContext('2d').drawImage(p.canvas,0,0,448,280);
                return canvas.toDataURL().split(',')[1];
            },{i,t,dt,u});
            fs.writeFileSync(path.join(out,'reel'+i+'_'+Math.round(u*100)+'.png'),Buffer.from(data,'base64'));
        }
    }
    await page.keyboard.press('Space');await page.waitForTimeout(80);
    await page.keyboard.press('3');
    assert.equal(await page.evaluate(()=>preview.player.directed),false);
    await page.keyboard.press('k');await page.keyboard.press('d');await page.waitForTimeout(140);
    assert.ok(await page.evaluate(()=>preview.player.directed&&preview.player.time>-34));
    await page.keyboard.press('d');
    assert.equal(await page.evaluate(()=>preview.player.directed),false);
    const download=page.waitForEvent('download',{timeout:4000});
    await page.keyboard.press('s');
    const snap=await download;
    assert.ok(snap.suggestedFilename().endsWith('.png'));
    assert.ok(fs.statSync(await snap.path()).size>50000);
    console.log('Clock, playback, manual override and PNG capture passed.');
});
