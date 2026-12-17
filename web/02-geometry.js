// The geometry builder keeps the complete scene in Wasm so any viewpoint
// can be revisited. On touch devices allocate GPU storage only for the
// parts in the C++ display list, including both sets of shadow casters.
class MobileMeshes{
    constructor(device){
        this.d=device;
        const e=device.e;
        this.vertices=new Uint8Array(device.memory,e.getVertices(),e.vertexBytes());
        this.indices=new Uint32Array(device.memory,e.getIndices(),e.indexCount());
        this.byStart=new Map();
        this.active=new Set();
        this.list=[];
        this.epoch=0;
        this.allowance=0;
    }
    describe(start,count){
        let low=Infinity,high=0;
        const ix=this.indices;
        for(let j=start;j<start+count;j++){
            low=Math.min(low,ix[j]);high=Math.max(high,ix[j]);
        }
        const span=high-low+1;
        // 65535 is reserved for fixed-index primitive restart in WebGL.
        const short=span<=65535;
        const batch={start,count,low,span,short,bytes:span*40+count*(short?2:4)};
        this.byStart.set(start,batch);
        return batch;
    }
    upload(b){
        const g=this.d.g;
        const indices=b.short?new Uint16Array(b.count):new Uint32Array(b.count);
        for(let i=0;i<b.count;i++)indices[i]=this.indices[b.start+i]-b.low;
        b.vao=g.createVertexArray();
        g.bindVertexArray(b.vao);
        b.vbo=g.createBuffer();g.bindBuffer(g.ARRAY_BUFFER,b.vbo);
        g.bufferData(g.ARRAY_BUFFER,this.vertices.subarray(b.low*40,(b.low+b.span)*40),g.STATIC_DRAW);
        b.ibo=g.createBuffer();g.bindBuffer(g.ELEMENT_ARRAY_BUFFER,b.ibo);
        g.bufferData(g.ELEMENT_ARRAY_BUFFER,indices,g.STATIC_DRAW);
        bindGeometry(g);
        g.bindVertexArray(null);
        this.active.add(b);
    }
    prepare(){
        const d=this.d,g=d.g,cmd=d.draws,epoch=++this.epoch;
        let stale=0,visible=0;
        for(let i=0;i<d.count;i++){
            const k=i*20,start=cmd[k+16],n=cmd[k+17];
            if(!n||!(cmd[k+18]&7)){this.list[i]=null;continue}
            const batch=this.byStart.get(start)||this.describe(start,n);
            if(n!==batch.count)throw Error('Changed mesh index range');
            this.list[i]=batch;
            if(batch.epoch!==epoch)visible+=batch.bytes;
            batch.epoch=epoch;
        }
        // Turning away during ascent hides up to 14 MiB of pad meshes.
        // Retain them within a 26 MiB working set. In more detailed
        // views keep the original 6 MiB budget for invisible geometry.
        const mib=1024*1024;
        this.allowance=d.frame[15]<82000?Math.min(14*mib,Math.max(6*mib,26*mib-visible)):6*mib;
        for(const b of this.active)if(b.epoch!==epoch)stale+=b.bytes;
        if(stale>this.allowance){
            const oldest=[...this.active].filter(b=>b.epoch!==epoch).sort((a,b)=>a.epoch-b.epoch);
            for(const b of oldest){
                g.deleteVertexArray(b.vao);g.deleteBuffer(b.vbo);g.deleteBuffer(b.ibo);
                b.vao=b.vbo=b.ibo=null;
                this.active.delete(b);
                stale-=b.bytes;
                if(stale<=this.allowance)break;
            }
        }
        for(let i=0;i<d.count;i++){
            const b=this.list[i];
            if(b&&!b.vao)this.upload(b);
        }
    }
    draw(i){
        const b=this.list[i];if(!b)return;
        const g=this.d.g;
        g.bindVertexArray(b.vao);
        g.drawElements(g.TRIANGLES,b.count,b.short?g.UNSIGNED_SHORT:g.UNSIGNED_INT,0);
    }
}
function bindGeometry(g){
    for(const [i,n,t,offset] of [[0,3,g.FLOAT,0],[1,3,g.FLOAT,12],[2,4,g.UNSIGNED_BYTE,24],[3,3,g.FLOAT,28]]){
        g.enableVertexAttribArray(i);g.vertexAttribPointer(i,n,t,i===2,40,offset);
    }
}
