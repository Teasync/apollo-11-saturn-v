// Instrument the production geometry upload path without a GPU. All
// rebased indices must resolve to the original bytes in Wasm. Also replay
// the actual C++ draw lists across time, including objects visible only in
// the near shadow or the distant shadow pass.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {edit,view,frames}=require('../tools/film/sequence.cjs');
const root=path.join(__dirname,'..');
const Mesh=new Function(fs.readFileSync(path.join(root,'web/02-geometry.js'),'utf8')+'\nreturn MobileMeshes;')();
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(
    process.argv[2]||path.join(root,'engine.wasm'))),{env:Math}).exports;
e.__wasm_call_ctors();e.initialize();
const memory=e.memory.buffer,c=new Float64Array(memory,e.getInput(),24);
const draws=new Int32Array(memory,e.getDraws(),128*20);
const vertices=new Uint8Array(memory,e.getVertices(),e.vertexBytes());
const indices=new Uint32Array(memory,e.getIndices(),e.indexCount());
const buffers=new Set(),arrays=new Set();
const all=vertices.byteLength+indices.byteLength;
let vao,array,live=0,peak=0,checked=0,uploads=0;
const g={
    ARRAY_BUFFER:1,ELEMENT_ARRAY_BUFFER:2,UNSIGNED_BYTE:3,FLOAT:4,TRIANGLES:5,
    UNSIGNED_SHORT:6,UNSIGNED_INT:7,STATIC_DRAW:8,
    createVertexArray(){const a={layout:[]};arrays.add(a);return a},
    bindVertexArray(a){if(a)assert(arrays.has(a));vao=a},
    deleteVertexArray(a){assert(arrays.delete(a))},
    createBuffer(){const b={};buffers.add(b);return b},
    bindBuffer(ref,b){assert(buffers.has(b));if(ref===1)array=b;else vao.ibo=b},
    deleteBuffer(b){assert(buffers.delete(b));live-=b.bytes},
    enableVertexAttribArray(){},
    vertexAttribPointer(i,n,type,normalized,stride,offset){
        vao.vbo=array;vao.layout[i]=[n,type,normalized,stride,offset];
    },
    bufferData(ref,data,hint){
        const b=ref===1?array:vao.ibo;
        assert.equal(hint,8);
        b.data=data;b.bytes=data.byteLength;live+=b.bytes;
        assert(buffers.has(b));peak=Math.max(peak,live);
    },
    drawElements(mode,count,type,offset){
        assert.equal(mode,5);assert.equal(offset,0);
        const k=20*this.i;
        const first=draws[k+16];
        assert.equal(count,draws[k+17]);
        assert(arrays.has(vao)&&buffers.has(vao.ibo)&&buffers.has(vao.vbo));
        if(vao.checked){assert.equal(first,vao.first);return}
        assert.deepEqual(vao.layout,[[3,4,false,40,0],[3,4,false,40,12],[4,3,true,40,24],[3,4,false,40,28]]);
        const pos=vao.vbo.data,ix=vao.ibo.data;
        assert.equal(pos.buffer,memory);
        const base=(pos.byteOffset-vertices.byteOffset)/40;
        assert(Number.isInteger(base)&&base>=0&&pos.byteLength%40===0);
        assert.equal(ix.length,count);
        assert.equal(type,ix.BYTES_PER_ELEMENT===2?6:7);
        const span=pos.byteLength/40;
        for(let j=0;j<count;j++){
            const code=ix[j];
            if(code>=span||code===65535&&type===6||indices[first+j]!==base+code)
                throw Error('Index mismatch at '+(first+j));
        }
        checked+=count;uploads++;vao.checked=true;vao.first=first;
    }
};
const frame=new Float32Array(memory,e.getFrame(),200);
const device={g,e,memory,draws,frame},geometry=new Mesh(device);
const sample=(input,wide=false,moving=false)=>{
    c.set(input);c[1]=wide?844/390:390/844;
    const w=moving?471:790,h=moving?1025:1709;
    c[2]=wide?h:w;c[3]=wide?w:h;
    const n=device.count=e.sample(moving?1:0);
    geometry.prepare();
    const used=new Set();
    for(let j=0;j<n;j++){
        const k=j*20;
        if((draws[k+18]&7)&&draws[k+17]){
            assert(geometry.list[j]?.vao);
            used.add(geometry.list[j]);
            g.i=j;geometry.draw(j);
        }
    }
    const bytes=[...used].reduce((a,b)=>a+b.bytes,0);
    assert(live>=bytes&&live-bytes<=geometry.allowance);
    assert(live<=Math.max(bytes+6*1024*1024,26*1024*1024));
    assert.equal(arrays.size,geometry.active.size);
    assert.equal(buffers.size,arrays.size*2);
    return [bytes,live];
};
let want=0,total=0;
for(let i=0;i<frames;i++){
    const key=view(i);key[13]=2;
    const [x,y]=sample(key);want+=x;total+=y;
}
const mb=x=>+(x*1e-6).toFixed(3);
console.log('Phone geometry, MB',{static:mb(all),meanVisible:mb(want/frames),meanAllocated:mb(total/frames),peak:mb(peak)});
assert(total/frames<all*.36&&peak<all*.8);
// Sweep from the horizon to almost vertically down and back. In these
// ascent views the second turn should reuse the complete working set.
for(const wide of [false,true])for(const t of [32,40,46,53,60,72,80]){
    const q=view(0);
    q[0]=t;q[4]=2;q[5]=q[6]=q[10]=q[11]=q[14]=0;
    q[9]=1;q[13]=wide?2:1;
    const turn=()=>{
        for(let j=0;j<=72;j++){
            q[8]=.68-.71*Math.cos(2*Math.PI*j/72);
            sample(q,wide,true);
        }
    };
    turn();
    const loaded=uploads;
    turn();
    assert.equal(uploads,loaded,'Repeated mesh upload at '+t+' s, landscape='+wide);
}
// Use exactly the same lens, time and resolution for both lists. The
// distant level is reversible and cannot affect a near, detailed view.
const triangles=(time,zoom,moving)=>{
    const q=view(0);
    q[0]=time;q[4]=2;q[5]=q[6]=q[10]=q[11]=q[14]=0;
    q[7]=1;q[8]=1.33;q[9]=zoom;q[13]=1;
    c.set(q);c[1]=471/1025;c[2]=471;c[3]=1025;
    const n=e.sample(moving?1:0);
    let total=0;
    for(let i=0;i<n;i++)if(draws[20*i+18]&1)total+=draws[20*i+17]/3;
    return total;
};
const distant=triangles(58,12,false);
assert(triangles(58,12,true)<distant-50000);
assert.equal(triangles(58,12,false),distant);
assert.equal(triangles(3,1,true),triangles(3,1,false));
for(const s of edit.slice().reverse()){
    const q=view(s.start),before=uploads;
    for(let m=0;m<2;m++)for(let i=0;i<4;i++){
        q[13]=i;q[7]+=.91;q[9]=[1.12,.067,6,32][i];
        sample(q,!!m);
    }
    const end=uploads;
    for(let i=0;i<20;i++)sample(q,true);
    assert.equal(uploads,end,'Identical views re-uploaded data');
    assert(end>=before);
}
for(const t of [-44,4.96,60,112,164.2,185.43,544,561,815,1214.3,4871,9800,12243.1,15421,15543]){
    for(let focus=0;focus<8;focus++){
        const c=view(0);c[0]=t;c[6]=focus;
        sample(c,!!(focus%2));
    }
}
console.log('Checked',checked,'rebased indices in',uploads,'uploads covering',geometry.byStart.size,
    'distinct ranges. Peak including unusual views',mb(peak),'MB');
