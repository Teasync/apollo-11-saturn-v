// Compute the adaptive first-stage exhaust field inside the same GL context
// that ray marches it. No readPixels, CPU triangle rasterizer or inter-API copy.
// The C++ solver supplies time-dependent coefficients and stratified seeds.
class ParcelField{
    static setup(d){
        if(!d.mobile||!d.hdr||!d.e.parcelSlices)return;
        const g=d.g;
        if(g.getParameter(g.ALIASED_POINT_SIZE_RANGE)[1]<2)return;
        try{
            d.makeProgram('parcels','parcel.frag','parcel.vert');
            d.makeProgram('spread','parcel-blur.frag');
            d.parcels=new ParcelField(d);
        }catch(err){
            console.warn('Using the CPU plume solver',err);
        }
    }
    constructor(d){this.d=d;this.renders=0}
    create(){
        const d=this.d,g=d.g;
        this.seeds=g.createBuffer();
        g.bindBuffer(g.ARRAY_BUFFER,this.seeds);
        g.bufferData(g.ARRAY_BUFFER,new Uint8Array(d.memory,d.e.parcelSeeds(),4096*32),g.STATIC_DRAW);
        this.vao=g.createVertexArray();g.bindVertexArray(this.vao);
        // Midpoint of each group of four stratified samples.
        g.vertexAttribPointer(0,4,g.FLOAT,false,128,64);
        g.vertexAttribPointer(1,3,g.FLOAT,false,128,80);
        g.vertexAttribIPointer(2,1,g.INT,128,92);
        for(let i=0;i<3;i++)g.enableVertexAttribArray(i);
        g.bindVertexArray(null);
        this.terms=g.createTexture();
        d.bind('mainTex',this.terms);
        g.texStorage2D(g.TEXTURE_2D,1,g.RGBA32F,67,240);
        d.filtering(g.TEXTURE_2D,g.NEAREST,g.CLAMP_TO_EDGE);
        // These fixed-size atlases survive view resizes and are immediately
        // released on leaving the part of the mission that uses them.
        this.targets=[];
        for(const fmt of [g.RGBA16F,g.RGBA16F,g.RGBA8]){
            const a=d.makeTarget(448,336,true,false,false,fmt);
            d.sized.pop();this.targets.push(a);
        }
    }
    release(){
        if(!this.targets)return;
        const g=this.d.g;
        for(const a of this.targets){g.deleteFramebuffer(a.fb);g.deleteTexture(a.tex)}
        g.deleteTexture(this.terms);g.deleteVertexArray(this.vao);g.deleteBuffer(this.seeds);
        this.targets=null;
    }
    solve(){
        const d=this.d,g=d.g,e=d.e;
        const address=e.parcelSlices();
        if(!address)return;
        if(!this.targets)this.create();
        const [planes,horizontal,image]=this.targets;
        g.disable(g.DEPTH_TEST);g.disable(g.SCISSOR_TEST);
        d.bind('mainTex',this.terms);
        g.texSubImage2D(g.TEXTURE_2D,0,0,0,67,240,g.RGBA,g.FLOAT,
            new Float32Array(d.memory,address,67*240*4));
        d.target(planes);d.use('parcels');
        g.clearColor(0,0,0,0);g.clear(g.COLOR_BUFFER_BIT);
        g.enable(g.BLEND);g.blendFunc(g.ONE,g.ONE);
        g.bindVertexArray(this.vao);
        g.drawArraysInstanced(g.POINTS,0,1024,3*240);
        g.disable(g.BLEND);
        const u=d.use('spread');
        d.bind('mainTex',planes.tex);g.uniform1i(u.vertical,0);
        d.quad('spread',horizontal);
        d.bind('mainTex',horizontal.tex);g.uniform1i(u.vertical,1);
        d.quad('spread',image);
        // A real 3D texture keeps the trilinear and light-ray lookups
        // in the original shaders. The whole transfer stays on the GPU.
        d.bind('carrierMap',d.tex.carrierMap,g.TEXTURE_3D);
        for(let i=0;i<48;i++)g.copyTexSubImage3D(g.TEXTURE_3D,0,0,0,i,(i%8)*56,(i>>3)*56,56,56);
        d.lastFanTime=d.ctrl[0];
        this.renders++;
    }
}
