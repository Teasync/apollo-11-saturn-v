// Bake the two sweeps through the high-rate ignition volume once. The
// original recording stays intact, followed by 16 reflection terms and
// one sparse, row-differenced byte channel. Downstream reads the same
// texels and the same four source positions no matter which camera is used.
const fs=require('node:fs'),zlib=require('node:zlib'),assert=require('node:assert/strict');
function engine(wasm){
    const e=new WebAssembly.Instance(new WebAssembly.Module(wasm),{env:Math}).exports;
    e.__wasm_call_ctors();e.initialize();
    const mem=e.memory.buffer;
    const [w,h,d,stride]=new Int32Array(mem,e.startShape(),4);
    const bytes=new Int32Array(mem,e.sliceShape(),4)[3];
    const input=new Uint8Array(mem,e.sliceBuffer(),bytes);
    const light=Buffer.from(mem,e.startLights(),64);
    function unpack(chunk){
        input.set(chunk);
        return Buffer.from(mem,e.unpackStart(chunk.length),w*stride*d*4);
    }
    function bake(chunk){
        const data=unpack(chunk);
        const sparse=Buffer.allocUnsafe((w+2)*h*d);
        let k=0;
        for(let z=0;z<d;z++)for(let y=0;y<h;y++){
            const base=(z*stride+y)*w*4+3;
            let a=0,b=w-1;
            while(a<w&&!data[base+4*a])a++;
            sparse[k++]=a;
            if(a===w)continue;
            while(!data[base+4*b])b--;
            sparse[k++]=b;
            let last=0;
            for(let x=a;x<=b;x++){
                const current=data[base+x*4];
                sparse[k++]=current-last;
                last=current;
            }
        }
        const header=Buffer.from([255,76,84,1,0,0,0,0]);
        header.writeUInt32LE(chunk.length,4);
        const lit=Buffer.concat([header,chunk,light,sparse.subarray(0,k)]);
        assert(lit.length<=bytes);
        return lit;
    }
    return {unpack,bake,light};
}
function update(raw,wasm){
    const {bake}=engine(wasm),result=[];
    for(let i=0;i<raw.length;){
        const end=i+8+raw.readUInt32LE(i+4);
        assert(end<=raw.length);
        const chunk=bake(raw.subarray(i+8,end));
        const h=Buffer.from(raw.subarray(i,i+8));
        h.writeUInt32LE(chunk.length,4);
        result.push(h,chunk);
        i=end;
    }
    return Buffer.concat(result);
}
if(require.main===module){
    const [source,wasm]=process.argv.slice(2);
    process.stdout.write(update(zlib.gunzipSync(fs.readFileSync(source)),fs.readFileSync(wasm)));
}
module.exports={engine};
