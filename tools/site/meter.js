// Opt-in, local measurement of successful draws. The display can present
// fewer pictures. Never wait on a fence, read back GL, or start another
// animation loop to measure the existing one.
function attachMeter(p){
    const node=document.createElement('aside');
    node.id='pace';
    node.setAttribute('aria-label','Playback performance');
    node.innerHTML='<div class="paceRate">Ready</div>'+
        '<svg viewBox="0 0 100 23" aria-hidden="true"><path class="paceGoal"/><path class="paceTrace"/></svg>'+
        '<div class="paceSize"></div><div class="pacePass">WebGL 2</div>';
    $('flight').after(node);
    const rate=node.querySelector('.paceRate'),size=node.querySelector('.paceSize');
    const name=node.querySelector('.pacePass'),goal=node.querySelector('.paceGoal');
    const trace=node.querySelector('.paceTrace');
    const samples=[];
    let next=0,old,passes=0,hits=0,steam=0,plume=0,setting='';
    const reset=()=>{
        samples.length=0;
        next=steam=plume=0;
    };
    function display(label,d,pass){
        rate.textContent=label;
        size.textContent=d.w+' × '+d.h;
        name.textContent=pass;
    }
    function read(t){
        const d=p.gpu;
        const key=p.quality+' '+p.pacing?.saver+' '+p.direction+' '+p.rate;
        if(old!==d||key!==setting){
            reset();
            old=d;setting=key;
            passes=d.parcels?.renders||0;hits=d.padAhead?.hits||0;
        }
        const rendered=d.parcels?.renders||0,decoded=d.padAhead?.hits||0;
        if(rendered!==passes)plume=t+450;
        if(decoded!==hits)steam=t+650;
        passes=rendered;hits=decoded;
        if(p.awaitingAir||p.scrubbing||p.failed||document.hidden){
            reset();
            return;
        }
        if(!p.playing){
            reset();
            trace.removeAttribute('d');goal.removeAttribute('d');
            display('Paused',d,'WebGL 2');
            return;
        }
        samples.push(t);
        while(samples.length>2&&(samples[1]<t-2000||samples.length>512))samples.shift();
        if(t<next||!p.telemetry||$('hud').hidden)return;
        next=t+240;
        const span=t-samples[0];
        const hz=span>=350?((samples.length-1)*1000/span).toFixed(1)+' fps':'Playing';
        const pass=d.stageFieldTime===d.ctrl[0]?(d.stageRaster?'GPU staging':'CPU staging'):
            plume>t?'GPU plume':steam>t?'Steam worker':
            d.lastFanTime===d.ctrl[0]&&p.time>=88&&p.time<=164?'CPU plume':
            d.waveRaster&&d.waveTime===d.ctrl[0]?'GPU water':'WebGL 2';
        display(hz,d,pass);
        // Two seconds from left to right. A taller peak means a longer
        // interval. Show the phone's current frame-time target as a rule.
        const y=dt=>22-Math.min(21,dt*.21);
        const level=y(p.pacing?.saver?50:1000/30);
        if(p.pacing)goal.setAttribute('d','M0 '+level+'h100');
        let line='';
        for(let i=1;i<samples.length;i++){
            line+=(i===1?'M':'L')+(100+(samples[i]-t)*.05).toFixed(1)+' '+y(samples[i]-samples[i-1]).toFixed(1);
        }
        if(line)trace.setAttribute('d',line);
        else trace.removeAttribute('d');
    }
    document.addEventListener('visibilitychange',reset);
    window.addEventListener('resize',reset);
    const draw=p.draw.bind(p);
    p.draw=force=>{
        const t=performance.now();
        const result=draw(force);
        read(t);
        return result;
    };
}
