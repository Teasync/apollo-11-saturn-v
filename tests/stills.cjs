// Test the interrupted exposure, camera focus, save-while-refining and
// the final negative independently of the browser's display buffer.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
require('./browser.cjs')(async(page,dir)=>{
    const start=async(name,mode,met,camera={},quality='cinema')=>{
        const data=await page.evaluate(({mode,met,camera,quality})=>{
            const p=preview.player;
            p.setPlayback(false);p.resetCamera();p.quality=quality;p.mode=mode;
            p.focus=camera[6]||0;
            p.seek(met);Object.assign(p.c,camera);p.resize();p.draw(true);
            document.getElementById('hud').hidden=true;
            return {width:p.canvas.width,height:p.canvas.height,initial:p.canvas.toDataURL().split(',')[1]};
        },{mode,met,camera,quality});
        if(name)fs.writeFileSync(path.join(dir,name+'Before.png'),Buffer.from(data.initial,'base64'));
        return data;
    };
    const completed=async(name,save=false)=>{
        const available=save?page.waitForEvent('download',{timeout:70000}):null;
        if(save)await page.keyboard.press('s');
        await page.waitForFunction(()=>{const p=preview.player;
            return p.failed||p.still&&p.still.i===p.still.n;
        },null,{timeout:70000});
        const result=await page.evaluate(()=>{
            const p=preview.player,s=p.still,g=p.gpu.g;
            if(p.failed||g.getError())throw Error('bad exposure');
            if(p.c.some((v,i)=>v!==s.control[i])||p.state.some((v,i)=>v!==s.readings[i]))throw Error('camera drift');
            p.gpu.develop(p.gpu.negative);
            return {n:s.n,t:p.time,lens:s.lens,image:p.canvas.toDataURL().split(',')[1]};
        });
        const bytes=Buffer.from(result.image,'base64');delete result.image;
        if(name)fs.writeFileSync(path.join(dir,name+'After.png'),bytes);
        if(save){
            const file=await (await available).path();
            // Canvas.toBlob can choose a different PNG compression level.
            // Compare the decoded camera pixels, including the alpha byte.
            const sharp=require('sharp');
            const pixels=src=>sharp(src).ensureAlpha().raw().toBuffer();
            const [png,expected]=await Promise.all([pixels(file),pixels(bytes)]);
            if(name)fs.copyFileSync(file,path.join(dir,name+'Saved.png'));
            assert.ok(png.equals(expected),'saved pixels differ from developed image');
        }
        console.log(result);
        return bytes;
    };
    await start(null,2,66.31,{9:.47});
    await page.waitForFunction(()=>preview.player.still?.i>=1);
    await page.mouse.move(330,274);await page.mouse.down();
    await page.mouse.move(292,275);await page.mouse.up();
    await page.waitForFunction(()=>preview.player.still&&preview.player.c[7]!==0);
    await page.keyboard.press('Space');
    await page.waitForFunction(()=>preview.player.playing&&!preview.player.still&&preview.player.time>66.36);
    const camera={7:.086,8:.032,9:.317,11:.104,22:1.577};
    const raw=await start('mistStill',2,66.347,camera);
    const img=await completed('mistStill',true);
    assert.ok(!img.equals(Buffer.from(raw.initial,'base64')));
    await completed(null,true);
    await start('moonStill',2,12242.18,{6:6,7:.011,8:-.26,9:.24,11:.493,21:-1.31,22:1.55},'high');
    await completed('moonStill',true);
    await start(null,2,66.347,camera);
    assert.ok(img.equals(await completed(null)),'exposure replay');
    await start('burnStill',2,6.298,{7:-.57,8:-.091,9:.046,11:-.506,18:.444,21:-.028,22:1.53});
    await completed('burnStill',true);
    console.log('Pause exposure, time, interruptions, replay and PNG checks passed');
});
