function reportFailure(error){
    console.error(error);
    const status=$('loading');
    status.hidden=false;
    status.textContent='Unable to render this view\n'+String(error).slice(0,540);
}
async function start(){
    const canvas=$('space');
    const {instance}=await WebAssembly.instantiate(decodeBinary(binary),{env:Math});
    const engine=instance.exports;
    engine.__wasm_call_ctors();
    engine.initialize();
    const device=new Device(canvas,engine);
    await Promise.all([device.init(),document.fonts.ready,Soundstage.preload(engine)]);
    const player=new FlightPlayer(device);
    let generation=0;
    canvas.addEventListener('webglcontextlost',ev=>{
        ev.preventDefault();
        generation++;
        cancelAnimationFrame(player.nextTick);player.idling=false;
        player.setPlayback(false);
        // A pending exposure can own a sync object from the lost context.
        // Leave its disposal to the browser and make a new exposure below.
        player.still=null;
        player.failed=true;
        $('loading').hidden=false;
        $('loading').textContent='Graphics paused. Waiting for your GPU…';
    });
    canvas.addEventListener('webglcontextrestored',async()=>{
        const restoring=generation;
        try{
            const gpu=new Device(canvas,engine);
            await gpu.init();
            if(generation!==restoring||gpu.g.isContextLost())return;
            player.pacing?.forget();player.pacing?.reset();
            player.gpu=gpu;
            player.failed=false;
            player.resize(true);
            player.draw(true);
            $('loading').hidden=true;
            player.nextTick=requestAnimationFrame(t=>player.tick(t));
        }catch(error){
            if(generation===restoring&&!player.gpu.g.isContextLost())reportFailure(error);
        }
    });
    addReturnLink();
    fromFilm(player);
    player.launch();
    $('loading').hidden=true;
    if(new URLSearchParams(location.search).has('test'))window.preview={get device(){return player.gpu},ctrl:device.ctrl,player};
}
start().catch(reportFailure);
