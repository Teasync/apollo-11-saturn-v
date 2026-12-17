// The engine and the dedicated decoder include the same C++ lighting
// calculation. Neither cross-origin isolation nor SharedArrayBuffer is needed.
'use strict';
let setup;
function openSolver(){
    const bytes=Uint8Array.from(atob('/*SOLVER*/'),v=>v.charCodeAt(0));
    return WebAssembly.instantiate(bytes,{env:Math}).then(({instance})=>{
        const e=instance.exports;
        e.__wasm_call_ctors();e.initialize();
        const mem=e.memory.buffer;
        const [x,y,z,capacity]=new Int32Array(mem,e.sliceShape(),4),n=x*y*z;
        return {e,mem,n,capacity};
    });
}
self.onmessage=async({data:{time,bytes,storage}})=>{
    try{
        const {e,mem,n,capacity}=await (setup??=openSolver());
        if(bytes.length>capacity)throw Error('Unexpected block size');
        new Uint8Array(mem,e.sliceBuffer(),capacity).set(bytes);
        const ptr=e.unpackSmoke(bytes.length,time);
        const support=16*8*21;
        const size=4*n+n/2+n/8+support+32;
        const dest=storage?.byteLength===size?storage:new ArrayBuffer(size);
        let offset=0;
        function copy(at,len){
            const view=new Uint8Array(dest,offset,len);
            view.set(new Uint8Array(mem,at,len));
            offset+=len;
            return view;
        }
        const field={time,storage:dest,
            density:copy(ptr,4*n),velocity:copy(e.sliceMotion(),n/2),
            products:copy(e.sliceProducts(),n/8),support:copy(e.sliceSupport(),support),
            bounds:new Float32Array(dest,offset,8)};
        field.bounds.set(new Float32Array(mem,e.sliceBounds(),8));
        self.postMessage(field,[dest]);
    }catch(error){self.postMessage({error:String(error)})}
};
