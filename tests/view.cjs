const path=require('node:path');
require('./browser.cjs')(async(page,out)=>{
 const shots=JSON.parse(process.argv[2]||'[["start",{}]]');
 for(const [name,data] of shots){
 if(data.viewport)await page.setViewportSize({width:data.viewport[0],height:data.viewport[1]});
 await page.waitForTimeout(100);
 const info=await page.evaluate(async({data})=>{
    const {device,ctrl,player}=window.preview;
    document.getElementById('hud').hidden=!data.ui;
    player.closeMenu();
    for(const k in data)if(Number.isFinite(+k))ctrl[k]=data[k];
    if(data.size){player.quality=data.size;player.resize(true)}
    if(data.ui){
        player.time=ctrl[0];player.mode=ctrl[4];player.focus=ctrl[6];player.presets[player.mode]=ctrl[5];
        player.controlsState();player.draw();
        if(data.menu)player.showMenu(data.menu);
    }else device.render();
    await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
    if(data.menu)await new Promise(r=>setTimeout(r,220));
    let g=device.g;
    return {calls:device.count,err:g.getError(),d:device.state[7].toFixed(1),alt:device.state[8].toFixed(1)};
 },{data});
 console.log(name,info);
 await page.screenshot({path:path.join(out,name+'.png'),timeout:10000});
 }
});
