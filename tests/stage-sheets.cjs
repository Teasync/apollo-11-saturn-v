// Check the WebAssembly and instanced WebGL staging interface at the
// same emission times, including repeated and backward seeks.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {view}=require('../tools/film/sequence.cjs');
const dir=path.resolve(__dirname,'..');
function engine(file){
    const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(file)),{env:Math}).exports;
    e.__wasm_call_ctors();e.initialize();
    const memory=e.memory.buffer,c=new Float64Array(memory,e.getInput(),24);
    const compute=t=>{
        c.set(view(1290));c[0]=t;c[1]=1;c[2]=472;c[3]=1022;c[13]=1;
        e.sample();e.preparePuffs();
    };
    const full=()=>Buffer.from(memory,e.stagingField(),76*76*102*4);
    return {compute,full,e,memory};
}
const {compute,full,e,memory}=engine(path.join(dir,'engine.wasm'));
const compare=process.argv[2]?engine(process.argv[2]):null;
const seeds=new Float32Array(memory,e.stageSeeds(),304*5);
const times=[];
for(let i=0;i<144;i++)times.push(162.11+i/30);
times.push(166.909);
let maxRows=0;
for(let j=0;j<304;j++){
    const i=j*5;
    const rr=seeds[i]**2+seeds[i+1]**2;
    assert(Math.abs(rr-(j+.5)/304)<1e-6);
    assert(seeds[i+2]>0&&seeds[i+3]>0&&seeds[i+4]>0);
}
const elapsed=[],cost=[],lengths=[];
const pose=t=>{
    compute(t);
    const start=performance.now(),count=e.stageCount();
    elapsed.push(performance.now()-start);
    assert(count>=0&&count<=12*157,'row limit at '+t);
    maxRows=Math.max(count,maxRows);
    const bytes=Buffer.from(memory,e.stageSheets(),count*96);
    const f=new Float32Array(bytes.buffer,bytes.byteOffset,count*24);
    for(let i=0;i<count;i++){
        const k=i*24;
        assert(f[k+3]>0&&f[k+3]<=.605);
        assert(f[k+7]>=0&&f[k+11]>=0&&f[k+11]<=.661);
        assert(Math.abs(f[k+20]**2+f[k+21]**2-1)<1e-6);
        for(let j=k;j<k+24;j++)assert(Number.isFinite(f[j]));
    }
    return bytes;
};
const data=[];
for(const t of times){
    data.push(Buffer.from(pose(t)));
    lengths.push(data.at(-1).length);
    const start=performance.now(),volume=full();
    cost.push(performance.now()-start);
    if(compare){
        compare.compute(t);
        const expected=compare.full();
        assert(volume.equals(expected),'Reference field changed at '+t);
    }
}
for(let i=times.length-1;i>=0;i--)assert(data[i].equals(pose(times[i])),'Changed time key '+i);
for(const t of [155,162.09,166.91,166.911,749,12041]){
    compute(t);assert.equal(e.stageCount(),-1);
}
function summary(x){
    x.sort((a,b)=>a-b);
    return [.5,.95,1].map(q=>Number(x[Math.floor(q*(x.length-1))].toFixed(3)));
}
console.log(times.length,'staging times,',maxRows,'peak emitters, sends',summary(lengths),'bytes');
console.log('Median, 95th percentile and peak times in ms. CPU volume',summary(cost),'GPU input preparation',summary(elapsed));
if(compare)console.log('All',76*76*102*4*times.length,'reference bytes match');
