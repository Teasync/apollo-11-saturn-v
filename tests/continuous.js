// Shared by the Playwright and WKWebView tests. Keep GL readbacks, new
// timers and interventions in the flight clock out of the timed interval.
function observeLaunch(saver){
    const {player:p,device:d}=preview;
    if(!p.pacing||p.rate!==1||p.time!==-20||p.quality!=='auto'||p.direction!==1||p.playing)
        throw Error('Expected unmodified mobile defaults');
    if(document.visibilityState!=='visible')throw Error('Playback test needs a visible page');
    p.pacing.savePower(saver);
    const log=[],render=d.render;
    const run=window.run={log,plugin:navigator.userAgent,hidden:false,saver};
    let stamp=-20;
    const visibility=()=>{if(document.visibilityState!=='visible')run.hidden=true};
    document.addEventListener('visibilitychange',visibility);
    const round=n=>Math.round(n*100)/100;
    function quantiles(x){
        x.sort((a,b)=>a-b);
        return [.5,.95,.99,1].map(q=>round(x[Math.floor((x.length-1)*q)]));
    }
    function stats(rows){
        const count=rows.length;
        if(count<2)return {count};
        const delta=rows.slice(1).map((r,i)=>r[1]-rows[i][1]);
        const seconds=(rows.at(-1)[1]-rows[0][1])/1000;
        const levels={};
        let pixels=0,cpu=0;
        for(const r of rows)levels[r[3]]=(levels[r[3]]||0)+1;
        // Use the same interval count for both workload rates and fps.
        // Pixels here are the main picture only. GPU time, power and
        // displayed frames cannot be inferred from the number of pixels.
        for(let i=1;i<count;i++){
            pixels+=rows[i][4]*rows[i][5];
            cpu+=rows[i][2];
        }
        return {from:round(rows[0][0]),to:round(rows.at(-1)[0]),count,
            fps:round((count-1)/seconds),intervals:quantiles(delta),
            cpu:quantiles(rows.map(r=>r[2])),above75:delta.filter(v=>v>75).length,levels,
            megapixelsPerSecond:round(pixels*1e-6/seconds),cpuMsPerSecond:round(cpu/seconds)};
    }
    function complete(){
        document.removeEventListener('visibilitychange',visibility);
        p.setPlayback(false);
        const bounds=[-20,-4,0,10,30,65,88,135,162.1,167,169];
        const groups=bounds.slice(1).map((b,i)=>stats(log.filter(r=>r[0]>=bounds[i]&&r[0]<b)));
        const gaps=log.slice(1).map((r,i)=>[round(r[1]-log[i][1]),round(r[0])])
            .sort((a,b)=>b[0]-a[0]).slice(0,8);
        Object.assign(run,{total:stats(log),groups,gaps,
            waves:d.waves?.renders||0,copies:d.parcels?.renders||0,stage:d.staging?.renders||0,
            skipped:p.pacing.skips,hits:d.padAhead?.hits||0,misses:d.padAhead?.misses||0,
            finished:true});
    }
    d.render=function(...args){
        const t=performance.now();
        const y=render.apply(this,args);
        if(p.playing&&!args[0]){
            const stop=performance.now();
            log.push([p.time,t,stop-t,p.pacing.level,d.w,d.h]);
            if(p.time>=stamp){
                console.log('Tracking '+p.time.toFixed(1)+' s, '+log.length+' frames, '+d.w+' × '+d.h);
                stamp+=20;
            }
            if(p.time>=168){
                d.render=render;
                queueMicrotask(complete);
            }
        }
        return y;
    };
}
if(typeof module!=='undefined')module.exports=observeLaunch;
