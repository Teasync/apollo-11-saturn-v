// Staging is a different physical field from the main exhaust. It spans
// only 4.81 seconds, and keeps the full spatial and emission resolution.
class StageField{
    static setup(d){
        if(!d.parcels||!d.e.stageCount||d.limit<1292)return;
        try{
            d.makeProgram('stageGrains','parcel.frag','parcel-stage.vert');
            d.makeProgram('stageReconstruct','parcel-stage.frag');
            d.staging=new StageField(d);
        }catch(error){console.warn('Using the CPU separation cloud',error)}
    }
    constructor(d){
        this.d=d;
        this.renders=0;
    }
    create(){
        const d=this.d,g=d.g;
        this.targets=[];
        this.vao=g.createVertexArray();
        g.bindVertexArray(this.vao);
        this.seeds=g.createBuffer();
        g.bindBuffer(g.ARRAY_BUFFER,this.seeds);
        g.bufferData(g.ARRAY_BUFFER,new Float32Array(d.memory,d.e.stageSeeds(),304*5),g.STATIC_DRAW);
        g.vertexAttribPointer(0,4,g.FLOAT,false,20,0);
        g.vertexAttribPointer(1,1,g.FLOAT,false,20,16);
        g.enableVertexAttribArray(0);g.enableVertexAttribArray(1);
        // Local emission data are shared by all grains from one outlet
        // on a 1/256 s time step. One draw covers the entire history.
        this.sheets=g.createBuffer();
        g.bindBuffer(g.ARRAY_BUFFER,this.sheets);
        g.bufferData(g.ARRAY_BUFFER,12*157*96,g.STREAM_DRAW);
        for(let i=0;i<6;i++){
            g.vertexAttribPointer(2+i,4,g.FLOAT,false,96,16*i);
            g.vertexAttribDivisor(2+i,1);
            g.enableVertexAttribArray(2+i);
        }
        g.bindVertexArray(null);
        for(const format of [g.RGBA16F,g.RGBA8]){
            const rows=format===g.RGBA16F?12:6;
            const target=d.makeTarget(17*76,rows*76,true,false,false,format);
            // Independent of the viewport. Resizing doesn't touch the
            // solver, and leaving this interval releases both targets.
            d.sized.pop();this.targets.push(target);
        }
    }
    release(){
        if(!this.targets)return;
        const g=this.d.g;
        for(const t of this.targets){g.deleteFramebuffer(t.fb);g.deleteTexture(t.tex)}
        g.deleteVertexArray(this.vao);g.deleteBuffer(this.seeds);g.deleteBuffer(this.sheets);
        this.targets=null;
    }
    solve(){
        const d=this.d,g=d.g;
        const count=d.e.stageCount();
        if(count<0)return false;
        if(!this.targets){
            try{this.create()}
            catch(error){
                this.release();d.staging=null;
                d.target(d.transparent);
                console.warn('Using the CPU separation cloud',error);
                return false;
            }
        }
        const [grain,cloud]=this.targets;
        d.target(grain);
        g.disable(g.BLEND);
        g.clearColor(0,0,0,0);
        g.clear(g.COLOR_BUFFER_BIT);
        if(count){
            g.bindBuffer(g.ARRAY_BUFFER,this.sheets);
            g.bufferSubData(g.ARRAY_BUFFER,0,new Float32Array(d.memory,d.e.stageSheets(),24*count));
            d.use('stageGrains');
            g.bindVertexArray(this.vao);
            g.enable(g.BLEND);g.blendFunc(g.ONE,g.ONE);
            g.drawArraysInstanced(g.POINTS,0,304,count);
            g.disable(g.BLEND);
        }
        d.bind('mainTex',grain.tex);
        d.quad('stageReconstruct',cloud);
        // Hardware trilinear sampling is used throughout the ray march.
        // The transfer never crosses back into JavaScript or CPU memory.
        d.bind('stagingMap',d.tex.stagingMap,g.TEXTURE_3D);
        for(let z=0;z<102;z++)
            g.copyTexSubImage3D(g.TEXTURE_3D,0,0,0,z,(z%17)*76,Math.floor(z/17)*76,76,76);
        d.bind('mainTex',d.main.tex);
        d.target(d.transparent);
        this.renders++;
        return true;
    }
    static update(d){
        const g=d.g,t=d.ctrl[0];
        const motion=Boolean(d.motion&&d.staging);
        if(!d.tex.stagingMap)d.volume('stagingMap',76,76,102,null,false);
        d.bind('stagingMap',d.tex.stagingMap,g.TEXTURE_3D);
        if(d.stageFieldTime===t&&d.stageRaster===motion)return;
        if(motion&&d.staging.solve()){
            d.stageFieldTime=t;d.stageRaster=true;
            return;
        }
        const address=d.e.stagingField();
        if(address){
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,76,76,102,g.RGBA,g.UNSIGNED_BYTE,
                new Uint8Array(d.memory,address,76*76*102*4));
            d.stageFieldTime=t;d.stageRaster=false;
        }
    }
    static trim(d,t){
        const active=t>162.1&&t<166.91;
        if(!d.motion||!active)d.staging?.release();
        if(!active&&d.tex.stagingMap){
            d.g.deleteTexture(d.tex.stagingMap);
            d.tex.stagingMap=null;d.stageFieldTime=null;
        }
    }
}
