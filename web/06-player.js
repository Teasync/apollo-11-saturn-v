class FlightPlayer{
    constructor(device){
        this.gpu=device;
        this.c=device.ctrl;
        this.state=device.state;
        this.canvas=device.canvas;
        this.time=initial;
        this.rate=1;this.direction=1;
        this.playing=false;this.scrubbing=false;this.telemetry=true;
        this.directed=false;this.lastCut=null;this.watch=true;
        this.presets=[0,0,0];this.focus=0;this.mode=2;
        this.passKm=10;this.impactCamera=false;
        this.quality=device.mobile?'auto':'high';this.resolution=1;this.shake=true;
        this.pacing=device.mobile?new PhonePacing():null;
        this.shutter=0;this.aperture=0;
        this.audio=new Soundstage(device.e);
        this.c.set([initial,1,1600,900,2,0,0,0,0,1,0,0,23,2,1,1,0,0,1,1,1,0,0,1]);
        this.menu=null;this.returnFocus=null;
        this.updatedAt=0;this.currentEvent=-1;this.t0=null;
        this.needsRender=true;this.sizes='';this.pointers=new Map();
        this.samples=[];this.adaptAt=0;this.smoothedFPS=60;
    }
    // A settled phone view schedules no frames. Any input, deferred
    // texture request, resize, or the visibility event wakes it again.
    get needsRender(){return this.dirty}
    set needsRender(value){
        this.dirty=value;
        if(value)this.wake();
    }
    wake(){
        if(!this.idling||this.failed||document.hidden)return;
        this.idling=false;
        this.nextTick=requestAnimationFrame(t=>this.tick(t));
    }
    launch(){
        this.buildTimeline();
        this.setupControls();
        this.setupCamera();
        this.controlsState();
        this.resize(true);
        this.draw(true);
        this.nextTick=requestAnimationFrame(t=>this.tick(t));
    }
    toast(text){
        if($('hud').hidden)return;
        clearTimeout(this.hintTimeout);
        const node=$('toast');
        node.textContent=text;node.classList.add('shown');
        this.hintTimeout=setTimeout(()=>node.classList.remove('shown'),2100);
    }
    enableSound(){
        if(!this.audio.muted)this.audio.enable().catch(error=>{console.warn(error);this.toast('Audio is unavailable in this browser');});
    }
    toggleSound(){
        this.audio.muted=!this.audio.muted;
        if(!this.audio.muted&&!this.audio.volume)this.audio.volume=.72;
        this.enableSound();
        this.controlsState();this.syncSound();
    }
    syncSound(force=false){
        this.audio.update(this.time,this.direction*this.rate,
            this.playing&&!this.scrubbing&&!document.hidden,this.state,force);
    }
    toggleTelemetry(){
        this.telemetry=!this.telemetry;
        $('flight').hidden=!this.telemetry;
        $('hud').classList.toggle('quiet',!this.telemetry);
        $('stats').setAttribute('aria-pressed',String(this.telemetry));
    }
    toggleCinema(){
        this.closeMenu();
        const hide=!$('hud').hidden;
        $('hud').hidden=hide;
        this.canvas.classList.toggle('cinema',hide);
        this.canvas.focus({preventScroll:true});
    }
    async fullscreen(){
        try{
            if(document.fullscreenElement)await document.exitFullscreen();
            else if(document.documentElement.requestFullscreen)await document.documentElement.requestFullscreen();
            else if(document.webkitFullscreenElement)document.webkitExitFullscreen();
            else document.documentElement.webkitRequestFullscreen();
        }catch{this.toast('Fullscreen is unavailable here. Press H for cinema view.')}
    }
    controlsState(){
        setIcon($('play'),this.playing?'pause':this.time===endTime?'repeat':'play');
        $('play').setAttribute('aria-label',this.playing?'Pause':'Play');
        $('play').title=(this.playing?'Pause':'Play')+' (Space)';
        setIcon($('sound'),this.audio.muted||!this.audio.volume?'mute':'sound');
        const desc=this.audio.muted?'Enable sound':'Mute sound';
        $('sound').title=desc+' (M)';$('sound').setAttribute('aria-label',desc);
        $('reverse').setAttribute('aria-pressed',String(this.direction===-1));
        $('reverse').title=this.direction===-1?'Resume forward playback (L)':'Reverse playback (J)';
        $('reverse').setAttribute('aria-label',this.direction===-1?'Resume forward playback':'Reverse playback');
        setText('rateLabel',this.directed?'Auto':this.rate+'×');
        $('highlights').setAttribute('aria-pressed',String(this.directed));
        const reelHint=this.directed?'Leave highlights':'Play highlights · '+reelDuration;
        $('highlights').title=reelHint+' (D)';
        $('highlights').setAttribute('aria-label',reelHint);
        setIcon($('full'),document.fullscreenElement?'shrink':'expand');
        for(const button of document.querySelectorAll('[data-mode]')){
            button.setAttribute('aria-pressed',String(this.mode===Number(button.dataset.mode)));
        }
        $('preset').hidden=this.mode===2;
        if(this.mode<2)setText('viewName',this.mode===1&&this.presets[1]===customPass?
            this.passKm+' km flyby':views[this.mode][this.presets[this.mode]][0]);
        $('stats').setAttribute('aria-pressed',String(this.telemetry));
    }
    setPlayback(on,dir=this.direction){
        this.direction=dir;
        if(on){
            if(this.time>=endTime&&dir>0)this.time=minTime;
            if(this.time<=minTime&&dir<0)this.time=endTime;
            this.enableSound();
        }
        this.playing=on;this.t0=performance.now();this.pacing?.reset();
        this.controlsState();this.needsRender=true;
        this.samples=[];this.adaptAt=this.t0+1900;
        this.syncSound(true);
    }
    setRate(value){
        this.leaveReel();
        this.rate=value;
        this.controlsState();
        this.syncSound(true);
    }
    nextEvent(direction){
        let e;
        if(direction<0)e=points.findLast(q=>q.at<this.time-.21)||points[0];
        else e=points.find(q=>q.at>this.time+.015)||points[points.length-1];
        this.seek(e.at,true);
    }
    seek(time,event=false){
        if(!Number.isFinite(time))return;
        // Keep the film optics while exploring the shot. A jump outside it
        // returns to a wide orbit around the active vehicle.
        if(this.shot && (time<this.shot.t0-1||time>this.shot.t1+1)){
            this.focus=0;this.mode=2;this.resetCamera();this.controlsState();
        }
        if(this.directed){
            this.leaveReel();this.focus=0;this.mode=2;this.resetCamera();this.controlsState();
        }
        this.time=clamp(time,minTime,endTime);this.t0=performance.now();
        // A chapter jump can frame the Sun. A drag or zoom takes control.
        // Scrubbing inside the shot keeps the same camera in both directions.
        if(this.skyShot!=null&&(event||Math.abs(this.time-this.skyShot)>182))this.resetCamera();
        const solar=event&&points.find(q=>q.sky&&q.at===time);
        if(solar){
            this.focus=0;this.mode=2;this.impactCamera=false;
            this.resetCamera();
            this.c.set(solar.sky,7);this.skyShot=time;
        }
        if(this.mode===1&&this.presets[1]>=3&&event&&Math.abs(this.time-this.c[12])>6.){
            this.c[12]=this.time+2.5;
            if(this.presets[1]>5)this.presets[1]=this.c[5]=5;
        }
        if(event&&(Math.abs(time-543.7)<.001||Math.abs(time-1213.7)<.001)){
            this.focus=time<600?1:2;this.impactCamera=true;
            this.mode=2;this.resetCamera();this.controlsState();
            this.toast('Following '+targets[this.focus]+' at ocean impact');
        }else if(event&&this.impactCamera){
            this.selectTarget(0,false);
        }
        if(this.focus>0&&this.focus<=4&&this.time>=this.state[23+this.focus]+this.state[34]){
            this.selectTarget(0,false);
        }
        if(event&&this.rate>5)this.setRate(1);
        if(event&&this.mode===0){
            this.c[0]=this.time;
            this.c[6]=this.focus;
            this.gpu.e.sample();
            if(this.state[18]){
                this.camera(2,false);
                this.toast('Switched to orbit beyond ground visibility');
            }
        }
        if(event)this.controlsState();
        if(this.time===endTime&&this.direction>0||this.time===minTime&&this.direction<0){
            this.setPlayback(false);
        }
        this.needsRender=true;this.forceAudio=true;
        this.updateTimeline();
    }
    resize(force=false){
        if(this.failed||this.gpu.g.isContextLost())return;
        const motion=this.pacing?.target(this);
        const q=this.pacing&&this.quality==='auto'&&!motion?'high':this.quality,auto=q==='auto';
        this.gpu.motion=motion;
        if(this.pacing)this.canvas.classList.toggle('paced',!!motion);
        this.gpu.adaptive=auto;
        let scale=auto?this.resolution:q==='cinema'?1.8:q==='high'?1.21:.78;
        const width=Math.max(1,innerWidth),height=Math.max(1,innerHeight);
        const mobile=Math.min(width,height)<650;
        if(mobile)scale*=Math.min(1.72,window.devicePixelRatio);
        // Start adaptive playback near 1.6 MP. Scale relative to the capped
        // viewport so each step still has an effect on a 4K display.
        if(auto)scale=Math.min(scale,this.resolution*Math.sqrt(1610000/(width*height)));
        const maxPixels=q==='cinema'?(this.gpu.mobile?3250000:8390000):q==='high'?3720000:q==='fast'?965000:2150000;
        scale=Math.min(scale,Math.sqrt(maxPixels/(width*height)),this.gpu.maxFrame/Math.max(width,height));
        if(motion)scale=Math.min(Math.sqrt(motion.pixels/(width*height)),this.gpu.maxFrame/Math.max(width,height),window.devicePixelRatio);
        const w=Math.max(2,Math.round(width*scale)),h=Math.max(2,Math.round(height*scale));
        this.c[13]=q==='cinema'?3:q==='fast'||auto&&this.resolution<.65?0:auto&&this.resolution<.925?1:2;
        if(motion)this.c[13]=motion.q;
        const key=w+'x'+h+':'+this.c[13]+':'+(motion?.pixels||0);
        if(!force&&this.sizes===key)return;
        this.sizes=key;this.gpu.w=0;this.gpu.size(w,h);
        this.needsRender=true;
    }
    adapt(ms,stamp){
        if(this.pacing||this.quality!=='auto'||document.hidden||ms>420||ms<=0||this.scrubbing)return;
        this.samples.push(ms);
        if(this.samples.length<35||stamp<this.adaptAt)return;
        const order=this.samples.slice().sort((a,b)=>a-b);
        const median=order[Math.floor(order.length*.55)];
        // A renderer regularly missing every third refresh still has a
        // median of 16.7 ms. Use the trimmed mean to catch those stalls.
        const count=Math.floor(order.length*.94);
        const dt=order.slice(0,count).reduce((a,b)=>a+b,0)/count;
        this.smoothedFPS=1000/dt;
        const old=this.resolution;
        if(median>29||dt>25.6)this.resolution=Math.max(.56,this.resolution-(dt>37?.18:.11));
        else if(dt<17.62)this.resolution=Math.min(1.16,this.resolution+.08);
        this.samples=[];this.adaptAt=stamp+(old>this.resolution?1900:3900);
        if(Math.abs(old-this.resolution)>.02)this.resize();
    }
    draw(force=false){
        if(this.failed||this.gpu.g.isContextLost())return;
        if(this.pacing&&this.pacing.target(this)!==this.gpu.motion)this.resize();
        this.cancelStill();
        const c=this.c;
        c[23]=this.directed||this.watch?1:0;
        c[0]=this.time;c[4]=this.mode;c[6]=this.focus;
        // Only the flyby menu maps several positions to a single camera
        // path. Every ground station has its own index in camera.hpp.
        c[5]=this.mode===1?(this.presets[1]===customPass?6:Math.min(5,this.presets[1])):this.presets[this.mode];
        c[14]=this.shake?(this.shot?(this.mode===0?.789:.55):1):0;c[19]=this.playing?this.direction*this.rate:0;
        this.gpu.dragging=this.scrubbing||this.pointers.size>0;
        this.gpu.render();
        this.updateReadings(force);
        this.syncSound(!!this.forceAudio);
        this.needsRender=false;this.forceAudio=false;
        this.startStill();
    }
    tick(stamp){
        // A lost GL context can be visible to the frame callback before
        // the browser dispatches webglcontextlost. Wait for restoration.
        if(this.failed||this.gpu.g.isContextLost())return;
        try{
            if(this.pacing&&!document.hidden&&(this.playing||this.needsRender)&&!this.pacing.begin(this,stamp)){
                this.nextTick=requestAnimationFrame(t=>this.tick(t));
                return;
            }
            if(this.playing&&!this.scrubbing&&!document.hidden){
                const elapsed=this.t0===null?0:Math.max(0,stamp-this.t0);
                this.t0=Math.max(this.t0||0,stamp);
                this.adapt(elapsed,stamp);
                if(this.directed){
                    this.time=reelAdvance(this.time,elapsed*.001*this.direction);
                    this.applyShot();
                    if((this.direction===1&&this.time===endTime)||(this.direction===-1&&this.time===cuts[0].t)){
                        this.leaveReel();this.setPlayback(false);
                    }
                }else this.time=clamp(this.time+elapsed*.001*this.direction*this.rate,minTime,endTime);
                if(this.time===endTime&&this.direction>0||this.time===minTime&&this.direction<0)this.setPlayback(false);
                if(this.focus>0&&this.focus<=4&&this.time>=this.state[23+this.focus]+this.state[34]){
                    if(this.time-elapsed*.001*this.direction*this.rate>=this.state[23+this.focus]+this.state[34]-.01){
                        this.selectTarget(0,false);
                    }else{
                        this.time=this.state[23+this.focus]+this.state[34]-.008;
                        this.setPlayback(false);
                        this.toast(targets[this.focus]+' reached the ocean');
                    }
                }
                this.needsRender=true;
            }
            if(!document.hidden){
                if(this.needsRender){
                    this.draw();
                    if(!this.needsRender)this.pacing?.submit(this,stamp);
                }
                else if(this.still)this.refine(stamp);
            }
        }catch(error){
            if(this.gpu.g.isContextLost())return;
            this.failed=true;this.setPlayback(false);reportFailure(error);return;
        }
        if(this.pacing&&(document.hidden||(!this.needsRender&&!this.playing&&
           (!this.still||this.still.i===this.still.n)))){
            this.idling=true;
            return;
        }
        this.nextTick=requestAnimationFrame(t=>this.tick(t));
    }
    updateTimeline(){
        const t=this.time;
        const current=indexAt(t);
        const progress=projectTime(t);
        $('rail').style.setProperty('--progress',progress*100+'%');
        $('rail').setAttribute('aria-valuenow',t.toFixed(2));
        $('rail').setAttribute('aria-valuetext',formatTime(t,1)+' '+points[current].title);
        $('prev').disabled=t<=minTime+.001;
        $('next').disabled=t>=endTime-.001;
        if(this.currentEvent!==current){
            this.currentEvent=current;
            for(const p of this.marks)p.el.classList.toggle('past',p.at<=t);
            if(this.menu==='chapters')document.querySelectorAll('#menuContent .item').forEach(el=>{
                el.classList.toggle('selected',Number(el.dataset.value)===current);
            });
        }
    }
    updateReadings(){
        const s=this.state,t=this.time,id=this.focus;
        this.updateTimeline();
        setText('clock',formatTime(t));setText('tenth','.'+(Math.floor(Math.abs(t)*10+.00001)%10));
        const free=id>0&&id<=5&&t>=timesOfRelease[id];
        const stage=Math.round(s[4]);
        setText('alt',s[0]>0&&s[0]<1000?formatNumber(s[0],1):formatNumber(s[0]/1000,s[0]>1000000?1:2));
        setText('altUnit',s[0]>0&&s[0]<1000?'m':'km');
        setText('vel',formatNumber(s[1],s[1]>0&&s[1]<100?1:0));
        setText('range',formatNumber(s[3]/1000,s[3]>1000000?1:2));
        setText('acc',formatNumber(s[2],2));
        setText('stage',stage===4?'LES':stage===3?'Skirt':stageNames[stage]||targets[stage]);
        const fuel=clamp(s[5])*100;
        setText('fuel',free&&(id===3||id===4)?'—':Math.round(fuel)+'%');
        $('fuelFill').style.width=fuel.toFixed(2)+'%';
        const wet=id>0&&id<=4&&t>=s[23+id];
        setText('phase',wet?'Ocean impact':free?'Ballistic flight':phaseName(t));
        setText('place',free?(targets[id]+' · '+targetNames[id]):placeName(t));
        setText('targetName',id===0?(t<162.3?'Saturn V':t<549?'S-II stack':t<11824.6?'S-IVB stack':t<12243.1?'Columbia':'Columbia + Eagle'):targets[id]);
        $('horizon').hidden=!s[18];
    }
    buildTimeline(){
        this.marks=[];
        const rail=$('rail');
        for(let i=0;i<=172;i++){
            const k=document.createElement('i');
            k.style.left=(i/172*100)+'%';if(i%4===0)k.className='tall';
            $('ticks').append(k);
        }
        for(const e of points){
            if(e.at===minTime||e.at===endTime)continue;
            const button=document.createElement('button');
            button.style.left=(e.pos*100)+'%';
            button.className='event '+(e.text?'major ':'')+(e.at===15419.1?'last ':'');
            if(e.text){
                button.innerHTML='<span>'+e.text+'</span>';
                button.style.zIndex='1';
            }
            button.dataset.id=String(e.i);
            if([0,162.3,709.33,11824.6,15419.1].includes(e.at))button.classList.add('priority');
            button.tabIndex=-1;
            button.setAttribute('aria-label',e.title+' '+formatTime(e.at,2));
            $('points').append(button);
            this.marks.push({...e,el:button});
        }
        function locate(event){
            const r=rail.getBoundingClientRect();
            const fraction=clamp((event.clientX-r.left)/r.width);
            const hit=event.target.closest('.event');
            const p=hit?points[Number(hit.dataset.id)]:null;
            return {p,t:p?p.at:projectTime(fraction,1),x:p?p.pos:fraction,width:r.width};
        }
        const onMove=e=>{
            const track=locate(e);
            if(this.scrubbing){
                if(e.shiftKey){
                    track.t=clamp(this.dragTime+(e.clientX-this.dragX)*.052,minTime,endTime);
                    track.x=projectTime(track.t);
                }
                if(Math.abs(e.clientX-this.dragX)>3)this.moved=true;
                if(!this.moved){track.t=this.dragTime;track.x=projectTime(track.t);}
                this.seek(track.t);
            }
            const bubble=$('bubble');
            bubble.hidden=false;
            bubble.firstElementChild.textContent=(this.scrubbing||!track.p)?points[indexAt(track.t)].title:track.p.title;
            bubble.lastElementChild.textContent=formatTime(track.t,1);
            const half=bubble.offsetWidth*.5;
            bubble.style.left=clamp(track.x*track.width,half,track.width-half)+'px';
        };
        rail.addEventListener('pointermove',onMove);
        rail.addEventListener('pointerleave',()=>{if(!this.scrubbing)$('bubble').hidden=true;});
        rail.addEventListener('pointerdown',e=>{
            if(e.button!==0)return;
            e.preventDefault();e.stopPropagation();
            const p=locate(e);
            this.scrubbing=true;this.moved=false;this.dragX=e.clientX;this.dragTime=p.t;
            this.dragEvent=p.p;
            rail.setPointerCapture(e.pointerId);
            this.syncSound();
            onMove(e);
        });
        const finish=()=>{
            if(!this.scrubbing)return;
            this.scrubbing=false;this.t0=performance.now();
            if(this.dragEvent&&!this.moved)this.seek(this.dragEvent.at,true);
            $('bubble').hidden=true;
            this.needsRender=true;
        };
        rail.addEventListener('pointerup',finish);
        rail.addEventListener('pointercancel',finish);
        rail.addEventListener('lostpointercapture',finish);
    }
}
