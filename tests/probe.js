// Runs inside a WKWebView against the local static distribution.
(async()=>{
    report(navigator.userAgent);
    const $=id=>document.getElementById(id);
    const wait=(fn,max=60000)=>new Promise((resolve,reject)=>{
        const start=performance.now();
        function loop(){
            if(fn())resolve();
            else if(performance.now()-start>=max)reject(Error('Timed out '+String(fn)));
            else setTimeout(loop,100);
        }
        loop();
    });
    function assert(t,msg){if(!t)throw Error(msg)}
    if($('movie')){
        const v=$('movie');
        v.muted=true;
        // Clicking the film button changes the URL to ?film. Save the
        // requested run length before that navigation changes the query.
        const full=new URLSearchParams(location.search).has('endToEnd');
        $('playFilm').click();
        const hidden=!full&&document.visibilityState==='hidden';
        if(hidden){
            await wait(()=>v.readyState>=1||v.error,22000);
            assert(!v.error,'Offscreen film metadata');
            v.pause();
            report('Occluded view, checking native metadata and seeks only');
        }else await wait(()=>v.currentTime>.32,22000);
        report(JSON.stringify({size:[v.videoWidth,v.videoHeight],duration:v.duration,source:v.src.split(':')[0]}));
        if(!hidden){
            const quality=()=>v.getVideoPlaybackQuality?.();
            const before=quality(),begin=v.currentTime,start=performance.now();
            let waits=0;
            let stamp=10,callbacks=0,gaps=0,gap=0,previous=null,token;
            const presented=(_,m)=>{
                callbacks++;
                if(previous!==null){
                    const duration=m.mediaTime-previous;
                    gap=Math.max(gap,duration);
                    if(duration>.075)gaps++;
                }
                previous=m.mediaTime;
                token=v.requestVideoFrameCallback(presented);
            };
            if(full&&v.requestVideoFrameCallback)token=v.requestVideoFrameCallback(presented);
            const sample=()=>{
                if(v.currentTime<stamp)return;
                const q=quality();
                report('Film '+JSON.stringify({time:v.currentTime,frames:q?.totalVideoFrames,
                    drops:q?.droppedVideoFrames,callbacks,gaps,gap,hidden:document.hidden}));
                stamp+=10;
            };
            if(full)v.addEventListener('timeupdate',sample);
            const stalled=()=>waits++;
            v.addEventListener('waiting',stalled);
            await wait(()=>v.error||(full?v.ended:v.currentTime>4.4),full?161000:16000);
            v.removeEventListener('waiting',stalled);
            v.removeEventListener('timeupdate',sample);
            if(token!=null)v.cancelVideoFrameCallback(token);
            assert(!v.error,'Playback '+v.error?.message);
            const after=quality();
            const frames=after?.totalVideoFrames-before?.totalVideoFrames;
            const drops=after?.droppedVideoFrames-before?.droppedVideoFrames;
            report('Real-time playback '+JSON.stringify({seconds:v.currentTime-begin,
                wall:(performance.now()-start)*.001,frames,drops,waits,ended:v.ended,callbacks,gaps,gap}));
            if(full)assert(v.ended&&Math.abs(v.currentTime-v.duration)<.18&&
                v.currentTime-begin>v.duration-3,'Incomplete full-length film playback');
            if(full&&v.requestVideoFrameCallback){
                assert(callbacks>(v.duration-begin)*24*.95,'Insufficient foreground frame callbacks');
            }
        }
        v.pause();
        $('filmText').value='0';
        $('filmText').dispatchEvent(new Event('change'));
        await wait(()=>v.textTracks[0]?.cues?.length,19000);
        report('Captions loaded '+v.textTracks[0].cues.length);
        const tests=v.duration>100?[8,235,427,637,1188,911,2020,2850,346]:[22,276,439,174,346];
        for(const n of tests){
            const target=(n+.5)/24;
            await new Promise(resolve=>{
                v.addEventListener('seeked',resolve,{once:true});
                v.currentTime=target;
            });
            await wait(()=>!v.seeking&&v.readyState>=2&&Math.abs(v.currentTime-(n+.5)/24)<.052,15000);
            await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
            const link=new URL($('phone3D').href);
            const f=Number(link.searchParams.get('frame'));
            report('Seek '+n+' read '+v.currentTime.toFixed(4)+' match '+f);
            assert(f===n,'Film handoff '+n+' got '+f);
        }
        assert(!$('filmQualityMenu'),'Unexpected film quality setting');
        if($('soundMenu')&&!$('soundMenu').hidden){
            const status=()=>({time:v.currentTime,paused:v.paused,frame:new URL($('phone3D').href).searchParams.get('frame'),
                text:Array.from(v.textTracks,t=>t.mode),caption:$('filmText').value});
            report('Before soundtrack '+JSON.stringify(status()));
            const inspect=event=>report('Film source '+event.type+' '+JSON.stringify({
                time:v.currentTime,ready:v.readyState,seek:v.seeking,error:v.error?.message,
                hidden:document.hidden,src:v.currentSrc.split('/').at(-1)}));
            for(const type of ['loadedmetadata','loadeddata','seeked','error','stalled','emptied'])v.addEventListener(type,inspect);
            for(const caption of [0,1]){
                $('filmText').value=String(caption);
                $('filmText').dispatchEvent(new Event('change'));
                await wait(()=>v.textTracks[caption]?.cues?.length,19000);
                for(const value of ['exterior','radio']){
                    $('filmMix').value=value;
                    $('filmMix').dispatchEvent(new Event('change'));
                    try{
                        await wait(()=>!v.seeking&&v.readyState>=2&&Math.abs(v.currentTime-346.5/24)<.05,24000);
                    }catch(error){inspect({type:'timeout'});throw error}
                    const frame=new URL($('phone3D').href).searchParams.get('frame');
                    const tracks=v.audioTracks?Array.from(v.audioTracks,t=>({
                        language:t.language,selected:t.enabled,label:t.label})):null;
                    report('Sound '+value+' '+v.src.split('/').at(-1).slice(-18)+' '+JSON.stringify({tracks,...status()}));
                    assert(v.paused&&v.textTracks[caption].mode==='showing'&&frame==='346','Soundtrack lost film state');
                    assert(v.textTracks.length===2&&$('filmText').value===String(caption),'Unexpected subtitle track');
                    if(v.src.startsWith('http')){
                        assert(v.src.endsWith(value==='exterior'?'ambient.m3u8':'flight.m3u8'),'Wrong audio playlist');
                    }
                }
            }
            for(const type of ['loadedmetadata','loadeddata','seeked','error','stalled','emptied'])v.removeEventListener(type,inspect);
        }
        $('closeFilm').click();
        assert(!$('theater').open,'Film did not close');
    }else{
        report('State '+document.visibilityState+' device '+navigator.maxTouchPoints+' window '+innerWidth+' × '+innerHeight);
        await wait(()=>window.preview||!$('problem').hidden,75000);
        assert(!!window.preview,$('reason').textContent);
        const {device:d,player:p}=preview;
        const g=d.g;
        report(JSON.stringify({hdr:d.hdr,floatLinear:d.linear,limit:d.limit,mobile:d.mobile,
            size:[d.w,d.h],wasm:d.memory.byteLength,quality:p.quality}));
        p.setPlayback(false);
        const mode=new URLSearchParams(location.search);
        if(mode.has('endurance')){
            const saver=mode.get('endurance')==='power';
            await wait(()=>p.idling);
            const size=[d.w,d.h];
            // Exercise the full, real-time Web Audio graph under rendering
            // load. Silence the probe after the limiter and the meter.
            assert(p.audio.prepare.length===2,'Requires isolated sound output');
            const context=new AudioContext({latencyHint:'interactive'});
            const meter=context.createAnalyser(),silent=context.createGain();
            silent.gain.value=0;
            meter.fftSize=1024;
            meter.connect(silent);silent.connect(context.destination);
            const wave=new Float32Array(meter.fftSize);
            await p.audio.prepare(context,meter);
            context.resume();
            await wait(()=>context.state==='running',10000);
            assert(p.audio.voice&&p.audio.volume&&!p.audio.muted,'Sound sources unavailable');
            const soundClock=context.currentTime;
            let peak=0,checks=0;
            observeLaunch(saver);
            $('play').click();
            await wait(()=>{
                if(p.time>=0&&p.time<=6){
                    meter.getFloatTimeDomainData(wave);
                    for(const v of wave)peak=Math.max(peak,Math.abs(v));
                    checks++;
                }
                return p.failed||(window.run.finished&&p.idling);
            },245000);
            const elapsed=context.currentTime-soundClock;
            report('Audio '+JSON.stringify({elapsed,checks,peak,rate:context.sampleRate}));
            await context.close();
            const {log,groups,total,hidden,gaps,skipped,hits,misses,waves,copies,stage}=window.run;
            assert(!p.failed&&!p.playing&&!d.motion&&p.idling,'Playback did not pause normally');
            assert(!g.isContextLost()&&g.getError()===g.NO_ERROR,'Playback WebGL fault');
            assert(d.w===size[0]&&d.h===size[1],'Missing paused resolution');
            for(const g of groups)report('Window '+JSON.stringify(g));
            report('Endurance '+JSON.stringify({total,saver,gaps,skipped,hits,misses,waves,copies,stage}));
            assert(!hidden&&groups.every(s=>s.count>1),'Incomplete foreground run');
            assert(waves>0&&copies>0&&stage>0&&hits>0,'Missing GPU fields or worker');
            assert(log.every((row,i)=>i===0||row[0]>=log[i-1][0]),'Clock reversed');
            assert(total.fps<=(saver?20.5:30.5),'Pacing exceeded cap');
            if(saver)assert(log.every(r=>r[4]*r[5]<345000),'Low power resolution');
            assert(elapsed>181&&peak>.05&&peak<=1.02&&checks>12,'Audio clock or level');
            report('PASS');return;
        }
        if(mode.has('pace')){
            assert(!document.hidden&&p.pacing,'Need a visible mobile WebKit process');
            await wait(()=>p.idling);
            p.audio.muted=true;
            const measure=async(t,duration,low=false)=>{
                p.setPlayback(false);p.pacing.savePower(low);
                p.scrubbing=true;p.seek(t);p.draw();
                await wait(()=>!p.needsRender&&!p.awaitingAir&&!p.failed,20000);
                const counts=()=>[d.padAhead.hits,d.padAhead.misses,p.pacing.skips,
                    d.waves?.renders||0,d.parcels?.renders||0,d.staging?.renders||0];
                const begin=counts(),ticks=[],cpu=[],render=d.render;
                d.render=function(...args){
                    const start=performance.now();
                    const result=render.apply(this,args);
                    if(p.playing&&!args[0]){
                        ticks.push(start);
                        cpu.push(performance.now()-start);
                    }
                    return result;
                };
                const requested=performance.now();
                p.scrubbing=false;p.setPlayback(true);
                await wait(()=>p.time>=t+duration&&ticks.length>3,18000);
                const fields=counts().map((v,i)=>v-begin[i]);
                d.render=render;
                const elapsed=ticks.at(-1)-ticks[0],size=[d.w,d.h];
                p.setPlayback(false);
                const dt=ticks.slice(1).map((v,i)=>v-ticks[i]);
                const q=list=>{
                    list.sort((a,b)=>a-b);
                    return [.5,.95,1].map(f=>Math.round(list[Math.floor((list.length-1)*f)]));
                };
                report('Pace '+JSON.stringify({t,low,firstMs:Math.round(ticks[0]-requested),frames:ticks.length,fps:+(dt.length*1000/elapsed).toFixed(1),
                    intervals:q(dt),cpu:q(cpu),long:dt.filter(x=>x>75).length,fields,size}));
                assert(!p.failed&&!g.isContextLost()&&!g.getError(),'GL playback failed');
            };
            for(const times of [[-20,3],[-4.12,4.67],[3.92,4.25],[21,3],[117,3.1],[161.95,5.04],[3.92,4.25,true],[117,3.1,true]])await measure(...times);
            await wait(()=>p.idling&&!d.motion);
            report('PASS');return;
        }
        // Seek in both directions and include a jump through each GPU plume pass.
        p.scrubbing=true;
        const points=[-20,-2.55,5.41,66.3,120.5,135.4,162.8,164.85,162.8,552.6,758.2,10014,11831.01,12229.38,15428,5.41];
        let first,front;
        for(const t of points){
            p.seek(t,true);p.draw(true);
            await wait(()=>!p.awaitingAir||p.failed,20000);
            // The WebGL canvas uses preserveDrawingBuffer:false. Read the
            // same synchronous draw, even on a cold asynchronous seek.
            p.draw(true);
            const pixels=new Uint8Array(d.w*d.h*4);
            g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,pixels);
            const err=g.getError();
            let code=0,total=0;
            for(let i=0;i<pixels.length;i+=4){
                total+=pixels[i]+pixels[i+1]+pixels[i+2];
                code=Math.imul(code,31)+pixels[i]|0;
            }
            const brightness=total*4/(3*pixels.length);
            if(t===5.41){if(first!==undefined)assert(first===code,'Non-reproducible image');first=code}
            if(t===162.8){if(front!==undefined)assert(front===code,'Staging replay changed');front=code}
            report('MET '+t+' mean '+brightness.toFixed(1)+' signature '+code+' GL '+err);
            assert(!err&&brightness>1&&brightness<253&&!p.failed,'Could not draw MET '+t);
            await new Promise(resolve=>setTimeout(resolve,800));
        }
        if(d.mobile&&d.hdr){
            assert(d.parcels?.renders>=2,'Missing accelerated parcel pass');
            assert(d.staging?.renders>=3,'Missing accelerated staging pass');
            assert(!d.staging.targets&&!d.tex.stagingMap,'Retained staging buffers');
            assert(d.waves?.renders>0,'Missing accelerated wave field');
            report('GPU parcel fields '+d.parcels.renders+' staging fields '+d.staging.renders+' wave fields '+d.waves.renders);
        }
        p.scrubbing=false;
        $('events').click();
        assert(p.menu==='chapters'&&$('menuContent').children.length>20,'Missing timeline');
        $('closeMenu').click();
        $('play').click();
        const time=p.time;
        await wait(()=>p.time>time+2.9,14000);
        $('play').click();
        report('Playback reached '+p.time.toFixed(3));
        if(p.pacing){
            report('Submitted '+p.pacing.submitted+' level '+p.pacing.level+
                ' waiting '+p.pacing.skips+' decoded ahead '+d.padAhead.hits+' fallback '+d.padAhead.misses);
            assert(!d.padAhead.failed,'Worker refused');
            await wait(()=>p.idling&&!p.gpu.motion,30000);
            const w=d.w,h=d.h;
            p.seek(117.7);await wait(()=>!p.awaitingAir&&p.idling,30000);
            assert(d.w===w&&d.h===h&&!p.failed&&!g.getError(),'Paused detail');
            if(d.hdr)assert(p.still?.n===4&&p.still.i===4,'Missing paused exposure');
            report('Idle camera recovered at '+w+' x '+h);
        }
    }
    report('PASS');
})().catch(e=>report('FAIL '+e+' '+e.stack?.slice(0,440)));
void 0;
