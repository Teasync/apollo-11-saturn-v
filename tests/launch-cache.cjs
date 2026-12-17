// Exercise the start-up tables and the rolling spray cache through seeks.
// Optionally compare the same samples against an older build of engine.wasm.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),{createHash}=require('node:crypto');
function load(file){
    const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(file)),{env:Math}).exports;
    e.__wasm_call_ctors();e.initialize();
    const mem=e.memory.buffer,c=new Float64Array(mem,e.getInput(),24);
    return (t,q,angle)=>{
        c.set([t,471/1025,471,1025,2,0,0,angle,1.33,1,0,0,1,q,0,0,0,0,0,0,0,0,0,0]);
        e.sample(1);
        if(t<25){
            const n=e.prepareWater(),m=e.prepareIce(0);
            assert(n<=e.waterCapacity()&&m<=e.iceCapacity());
            return createHash('sha256').update(new Uint8Array(mem,e.getWater(),n*48))
                .update(new Uint8Array(mem,e.getIce(),m*48)).digest('hex');
        }
        const p=e.parcelSlices();
        return p?new Float32Array(mem,p,48*5*67*4):null;
    };
}
const sample=load(path.join(__dirname,'../engine.wasm'));
const reference=process.argv[2]?load(process.argv[2]):null;
const cases=[];
for(let i=0;i<72;i++)cases.push([.37+i*.34,i%4,.21*i]);
for(let i=0;i<48;i++)cases.push([3.4+i/30,1,.14*i]);
const hashes=cases.map(args=>sample(...args));
assert(new Set(hashes).size>60);
for(let i=cases.length-1;i>=0;i--){
    assert.equal(sample(...cases[i]),hashes[i]);
    if(reference)assert.equal(hashes[i],reference(...cases[i]));
}
let count=0,max=0;
for(let i=0;i<64;i++){
    const t=97+((i*17)%64)*1.03;
    const a=sample(t,1,.02*i);
    assert(a&&a.some(x=>x!==0));
    sample(120,1,.9);
    const b=sample(t,1,.02*i);
    assert.deepEqual(a,b);
    if(reference){
        const ref=reference(t,1,.02*i);
        for(let j=0;j<a.length;j++)max=Math.max(max,Math.abs(a[j]-ref[j]));
    }
    count+=a.length;
}
assert(max<1e-6);
console.log(cases.length,'release samples and',count,'plume coefficients replayed exactly.');
if(reference)console.log('Maximum coefficient difference from reference',max);
