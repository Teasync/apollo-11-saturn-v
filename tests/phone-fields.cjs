// Compare every key returned by the actual phone Worker with the inline
// C++ path, including the radiance, velocity, bounds and sparse masks.
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {Worker}=require('node:worker_threads'),{once}=require('node:events');
const root=path.resolve(process.argv[2]||'sites/apollo-11/dist');
const player=fs.readFileSync(path.join(root,'player.js'),'utf8');
const script=player.match(/const smokeWorkerURL='([^']+)'/)[1];
const body=fs.readFileSync(path.join(root,script),'utf8');
const files=JSON.parse(player.match(/^const files=(.+);$/m)[1]);
const shared=files.shared;
const bytes=key=>zlib.gunzipSync(fs.readFileSync(path.join(root,shared[key].url)));
const e=new WebAssembly.Instance(new WebAssembly.Module(bytes('binary')),{env:Math}).exports;
e.__wasm_call_ctors();e.initialize();
const mem=e.memory.buffer,shape=new Int32Array(mem,e.sliceShape(),4);
const size=shape[0]*shape[1]*shape[2],scratch=new Uint8Array(mem,e.sliceBuffer(),shape[3]);
const equal=(a,ptr,n,what)=>assert(a&&a.byteLength===n&&Buffer.from(a.buffer,a.byteOffset,n).equals(Buffer.from(mem,ptr,n)),what);
async function test(){
    const worker=new Worker(
        'const {parentPort}=require("node:worker_threads");globalThis.self={postMessage:(v,l)=>parentPort.postMessage(v,l)};'+
        'parentPort.on("message",data=>self.onmessage({data}));\n'+body,{eval:true});
    let storage,total=0,count=0,dry=null;
    try{
        const rows=[];
        for(const [key,file] of Object.entries(shared)){
            if(file.series!=='deluge')continue;
            const values=bytes(key);
            for(let i=0;i<values.length;){
                const time=values.readFloatLE(i),n=values.readUInt32LE(i+4);
                rows.push({time,n,chunk:values.subarray(i+8,i+8+n)});
                i+=8+n;
            }
        }
        // Also revisit discontinuous times, crossing the ignition transient.
        const extras=[204,76,1,160,86,164,13,72,88,112,74,197];
        for(const {time,n,chunk} of [...rows,...extras.map(i=>rows[i])]){
            const view=new Uint8Array(chunk),next=once(worker,'message');
            worker.postMessage({time,bytes:view,storage},storage?[storage,view.buffer]:[view.buffer]);
            assert.equal(view.byteLength,0);
            if(storage)assert.equal(storage.byteLength,0);
            scratch.set(chunk);
            const p=e.unpackSmoke(n,time);
            const [data]=await next;
            assert(!data.error,data.error);assert.equal(data.time,time);
            equal(data.density,p,4*size,'steam '+time);
            equal(data.velocity,e.sliceMotion(),size/2,'motion '+time);
            equal(data.products,e.sliceProducts(),size/8,'products '+time);
            equal(data.support,e.sliceSupport(),16*8*21,'support '+time);
            equal(data.bounds,e.sliceBounds(),32,'bounds '+time);
            if(n===shape[1]*shape[2]*1.25){
                const state=Buffer.from(data.storage,0,data.storage.byteLength-32);
                dry??=Buffer.from(state);
                assert(state.equals(dry),'Texture changed with no wet runs');
                e.dryBounds(time);
                equal(data.bounds,e.sliceBounds(),32,'dry bounds '+time);
            }
            storage=data.storage;total+=storage.byteLength;count++;
        }
        console.log('Matched',rows.length,'deluge keys and',count-rows.length,'out-of-order requests,',total,'bytes');
    }finally{await worker.terminate()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
