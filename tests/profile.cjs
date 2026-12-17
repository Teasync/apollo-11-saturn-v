require('./browser.cjs')(async page=>{
    console.log(await page.evaluate(()=>{
        const {device}=preview;
        const g=device.g,debug=g.getExtension('WEBGL_debug_renderer_info');
        return {renderer:debug&&g.getParameter(debug.UNMASKED_RENDERER_WEBGL),hdr:device.hdr,msaa:!!device.msaa,
            wasmMB:device.memory.byteLength/(1024*1024),frame:[device.w,device.h]};
    }));
    const mode=process.argv[2]||'default',frames=Number(process.argv[3]||50);
    for(const start of JSON.parse(process.argv[4]||'[-20,3,11,40,83,165,750,12000]')){
        const result=await page.evaluate(async({start,mode,frames})=>{
            const {player,device}=preview;
            if(mode==='default')player.pointers.set(0,{});
            else if(mode!=='still'){player.quality=mode;player.resize();}
            player.seek(start);player.draw();
            const spans=[],calls=[],costs=[];
            let previous=0;
            for(let i=0;i<frames+9;i++){
                const t=await new Promise(requestAnimationFrame);
                player.time=start+i/60;
                const begin=performance.now();
                player.draw();
                if(i>8){
                    spans.push(t-previous);calls.push(device.count);
                    costs.push(performance.now()-begin);
                }
                previous=t;
            }
            const average=a=>a.reduce((s,q)=>s+q,0)/a.length,fmt=x=>Math.round(x*10)/10;
            const ms=average(spans),med=a=>a.sort((x,y)=>x-y)[Math.floor(a.length*.5)];
            return {fps:fmt(1000/ms),ms:fmt(ms),p50:fmt(med(spans)),cpu:fmt(average(costs)),calls:fmt(average(calls)),err:device.g.getError()};
        },{start,mode,frames});
        console.log(start,result);
    }
});
