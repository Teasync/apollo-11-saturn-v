// The adaptive renderer advances the same 128-square ocean and lagoon
// spectra as C++. A Stockham transform alternates between two atlases.
// The output is written directly into the wave layers of the shared
// texture. No retained time history or GPU to CPU synchronization.
class WaveField{
    static setup(d){
        if(!d.mobile||!d.hdr||!d.e.waveAtlas||d.limit<896)return;
        try{
            for(const [name,flag] of [['waveStart','START'],['waveStep','STEP'],['waveSea','SEA'],['waveLake','LAGOON']])
                d.makeProgram(name,'parcel-wave.frag','full.vert','#define WAVE_'+flag+'\n');
            d.waves=new WaveField(d);
        }catch(error){console.warn('Using C++ surface waves',error)}
    }
    constructor(d){
        this.d=d;
        this.renders=0;this.sheltered=0;
        this.info=new Float32Array(d.memory,d.e.waveInfo(),28);
    }
    create(){
        const d=this.d,g=d.g;
        this.targets=[];this.destinations=[];
        this.spectrum=g.createTexture();
        d.bind('mainTex',this.spectrum);
        g.texStorage2D(g.TEXTURE_2D,1,g.RGBA32F,128,896);
        d.filtering(g.TEXTURE_2D,g.NEAREST,g.CLAMP_TO_EDGE);
        for(let i=0;i<7;i++){
            const ptr=d.e.waveAtlas(i);
            g.texSubImage2D(g.TEXTURE_2D,0,0,128*i,128,128,g.RGBA,g.FLOAT,
                new Float32Array(d.memory,ptr,128*128*4));
        }
        for(let i=0;i<2;i++){
            const f=d.makeTarget(128,896,true,false,false,g.RGBA32F);
            d.sized.pop();this.targets.push(f);
        }
        for(const [first,n] of [[0,4],[23,3]]){
            const dst={fb:g.createFramebuffer(),w:128,h:128};
            this.destinations.push(dst);d.target(dst);
            const buffers=[];
            for(let j=0;j<n;j++){
                const at=g.COLOR_ATTACHMENT0+j;
                buffers.push(at);
                g.framebufferTextureLayer(g.FRAMEBUFFER,at,d.tex.dynamics,0,first+j);
            }
            g.drawBuffers(buffers);
            if(g.checkFramebufferStatus(g.FRAMEBUFFER)!==g.FRAMEBUFFER_COMPLETE)
                throw Error('Wave texture array cannot be attached');
        }
        const u=d.use('waveStart');
        g.uniform4fv(u['waveInfo[0]'],this.info);
    }
    release(){
        if(!this.targets)return;
        const g=this.d.g;
        for(const t of this.targets){g.deleteFramebuffer(t.fb);g.deleteTexture(t.tex)}
        for(const t of this.destinations)g.deleteFramebuffer(t.fb);
        g.deleteTexture(this.spectrum);
        this.targets=this.destinations=this.spectrum=null;
    }
    trim(height){if(height>157000)this.release()}
    solve(t,pond){
        const d=this.d,g=d.g;
        if(!this.targets){
            try{this.create()}
            catch(error){
                this.release();d.waves=null;
                d.bind('mainTex',d.main.tex);
                d.target(null);
                console.warn('Using C++ surface waves',error);
                return false;
            }
        }
        g.disable(g.BLEND);g.disable(g.DEPTH_TEST);
        g.bindVertexArray(d.empty);
        let [src,dst]=this.targets;
        src.h=dst.h=pond?896:512;
        d.target(src);
        d.bind('mainTex',this.spectrum);
        const start=d.use('waveStart');
        g.uniform1f(start.missionTime,t);
        g.drawArrays(g.TRIANGLES,0,3);
        const u=d.use('waveStep');
        for(let axis=0;axis<2;axis++){
            g.uniform2i(u.direction,1-axis,axis);
            for(let span=1;span<(axis?64:128);span*=2){
                d.target(dst);
                d.bind('mainTex',src.tex);
                g.uniform1i(u.spanHalf,span);
                g.drawArrays(g.TRIANGLES,0,3);
                const next=dst;dst=src;src=next;
            }
        }
        d.bind('mainTex',src.tex);
        d.quad('waveSea',this.destinations[0]);
        if(pond){d.quad('waveLake',this.destinations[1]);this.sheltered++}
        d.target(null);
        d.bind('mainTex',d.main.tex);
        this.renders++;
        return true;
    }
}
