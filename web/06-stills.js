// A pause in High or Cinema is an interruptible exposure. Show the initial
// sharp frame immediately. Keep both the clock and the telemetry pinned to
// the center of the shutter, including while saving or switching cameras.
Object.assign(FlightPlayer.prototype,{
    exposureReading(){
        if(this.menu!=='settings')return;
        const meter=$('photoReading'),s=this.still;
        if(!meter)return;
        const active=this.quality==='cinema'||this.quality==='high'||this.pacing&&this.quality==='auto';
        meter.hidden=!active;
        if(!active)return;
        if(!s?.lens||this.needsRender){
            meter.textContent=this.playing?'Pause to expose a frame':'Focusing…';
            return;
        }
        const time=s.duration?'1/'+Math.round(1/s.duration)+' s':'Freeze';
        const aperture='ƒ/'+s.lens.iris.toFixed(1);
        meter.textContent=time+'  ·  '+aperture+'  ·  '+(s.i===s.n?s.n+' samples':s.i+' / '+s.n);
    },
    cancelStill(){
        const s=this.still;
        if(!s)return;
        this.still=null;
        if(s.fence)s.gl.deleteSync(s.fence);
        if(s.n>4)$('options').style.removeProperty('--develop');
        this.exposureReading();
        if(s.save)this.toast('Camera moved · image capture canceled');
    },
    startStill(){
        if(this.playing||this.scrubbing||!this.gpu.hdr)return;
        const cinema=this.quality==='cinema';
        if(this.gpu.motion||(!cinema&&this.quality!=='high'&&!(this.pacing&&this.quality==='auto')))return;
        const window=shutterWindow(this);
        const n=window>0||this.aperture
            ? (cinema?32:16)+(window>=.005&&this.shutter>0?16:0)
            : cinema?16:4;
        const d=this.gpu;
        this.still={at:performance.now()+175,n,i:0,gl:d.g,control:this.c.slice(),
            readings:this.state.slice(),save:false,width:d.w,height:d.h,
            shutter:this.shutter,window,aperture:this.aperture};
        if(this.pacing)this.wake();
        this.exposureReading();
    },
    refine(stamp){
        const s=this.still,d=this.gpu,g=d.g;
        if(!s||s.i===s.n||this.pointers.size||stamp<s.at)return;
        if(this.playing||this.scrubbing||g!==s.gl||s.width!==d.w||s.height!==d.h||
           s.shutter!==this.shutter||s.aperture!==this.aperture||
           s.control.some((v,i)=>this.c[i]!==v))return this.cancelStill();
        if(s.fence){
            const result=g.clientWaitSync(s.fence,0,0);
            if(result===g.TIMEOUT_EXPIRED)return;
            if(result===g.WAIT_FAILED)return this.cancelStill();
            g.deleteSync(s.fence);s.fence=null;
        }
        const {i,n}=s;
        d.dragging=false;
        if(!i){
            s.lens=d.focusLens(n);
            if(s.aperture)s.lens.iris=s.aperture;
            s.duration=exposureTime(d,s);
        }
        const step=s.duration/n;
        try{
            this.c[0]=s.control[0]+(i+.5-n*.5)*step;
            d.render({...s.lens,...stillRay(s),frame:-1,phase:((i+.5)*.61803398875)%1,
                first:i===0,last:i+1===n,weight:1/n,step,ice:step>0?3:1});
        }finally{
            this.c[0]=s.control[0];
            this.state.set(s.readings);
        }
        if(++s.i<n){
            if(n>4)$('options').style.setProperty('--develop',(s.i/n)+'turn');
            // Keep the queue short even while rendering a long exposure.
            s.fence=g.fenceSync(g.SYNC_GPU_COMMANDS_COMPLETE,0);
            g.flush();
        }else{
            if(n>4)$('options').style.removeProperty('--develop');
            if(s.save){s.save=false;this.downloadStill()}
        }
        this.exposureReading();
    }
});
