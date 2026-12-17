// Phones use a short queue and a 30 Hz presentation target. Keep elapsed
// mission time independent of the number of frames the display can present.
// All panning, audio and telemetry still refer to the current mission time.
const touchScales=[
    // Main picture pixels, volume resolution fraction, shadow edge, shader level.
    [148000,.47,768,0],[227000,.50,1024,0],[342000,.53,1024,1],
    [483000,.55,1280,1],[674000,.57,1536,2],[940000,.59,1536,2]
].map(([pixels,volume,shadow,q])=>({pixels,volume,shadow,q}));
class PhonePacing{
    constructor(){
        this.saver=false;
        try{this.saver=localStorage.getItem('apollo.player.lowPower')==='on'}catch{}
        this.level=2;this.nextDue=0;this.lastDraw=null;this.lastStep=0;
        this.skips=0;this.submitted=0;this.reset();
    }
    savePower(on){
        this.saver=Boolean(on);
        this.reset();
        try{localStorage.setItem('apollo.player.lowPower',this.saver?'on':'off')}catch{}
    }
    reset(){
        this.samples=0;this.slow=0;this.early=0;
        this.lastDraw=null;this.nextDue=0;this.headroom=false;
    }
    target(p){
        if(p.quality==='fast')return touchScales[1];
        if(p.quality!=='auto'||!(p.playing||p.scrubbing||p.pointers.size))return null;
        return touchScales[this.saver?Math.min(2,this.level):this.level];
    }
    forget(){
        if(this.fence&&!this.gl.isContextLost())this.gl.deleteSync(this.fence);
        this.fence=null;
    }
    begin(p,stamp){
        // Never wait on the CPU for a GPU result. Allow input handlers,
        // streaming and Web Audio to run while the last frame finishes.
        if(this.fence){
            if(this.gl!==p.gpu.g)this.fence=null;
            else {
                const g=this.gl,status=g.clientWaitSync(this.fence,0,0);
                if(status===g.TIMEOUT_EXPIRED&&stamp-this.issued<1800){
                    this.skips++;return false;
                }
                if(status!==g.WAIT_FAILED&&stamp-this.issued<25)this.headroom=true;
                this.forget();
            }
        }
        const playing=p.playing&&!p.scrubbing&&!p.awaitingAir;
        if(!playing){this.reset();return true}
        if(stamp<this.nextDue-2.8)return false;
        const dt=this.lastDraw===null?0:stamp-this.lastDraw;
        if(p.quality==='auto'&&dt>0){
            // Reduce the pixel budget as soon as we miss several refreshes.
            // Raising resolution needs several seconds of *measured* idle
            // time. This avoids alternating between costly reallocations.
            this.samples++;
            if(dt>(this.saver?58:42))this.slow+=dt>(this.saver?88:70)?2:1;
            if(this.headroom)this.early++;
            const down=this.slow>=4&&stamp-this.lastStep>400;
            const up=this.samples>=92&&this.slow<=2&&this.early>this.samples*.82&&
                     stamp-this.lastStep>4000;
            if(down||up||this.samples>=135){
                const old=this.level;
                if(down)this.level=Math.max(0,old-1);
                else if(up&&!this.saver)this.level=Math.min(touchScales.length-1,old+1);
                if(old!==this.level)this.lastStep=stamp;
                this.samples=this.slow=this.early=0;
            }
            p.smoothedFPS=p.smoothedFPS*.88+.12*1000/dt;
        }
        this.headroom=false;
        this.lastDraw=stamp;
        const step=this.saver?50:1000/30;
        // Hold phase through small display jitter. On a genuinely late
        // frame, resume from this refresh instead of submitting a burst.
        this.nextDue=(Math.abs(this.nextDue-stamp)<5?this.nextDue:stamp)+step;
        return true;
    }
    submit(p,stamp){
        if(!p.playing&&!p.scrubbing&&!p.pointers.size)return;
        const g=p.gpu.g;
        this.forget();
        this.gl=g;this.issued=stamp;
        this.fence=g.fenceSync(g.SYNC_GPU_COMMANDS_COMPLETE,0);
        this.submitted++;
        // The animation callback ends at the presentation boundary. The
        // browser will submit the batch without an explicit gl.finish().
    }
}
