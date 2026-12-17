// Check actual density on both splashdowns across the full birth interval,
// the return of the crown, and an interrupted replay. Every parcel needs a
// stable velocity and onset, independently of whether its neighbours exist.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {camera}=require('../tools/film/capture.cjs');
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]||'engine.wasm')),{env:Math}).exports;
e.__wasm_call_ctors();e.initialize();
const memory=e.memory.buffer,input=new Float64Array(memory,e.getInput(),24);
const f=new Float32Array(memory,e.getFrame(),200),count=88*56*120;
for(const [focus,time] of [[1,543.7],[2,1213.7]]){
    const observe=met=>{
        input.set(camera({0:met,1:16/9,2:1920,3:1080,6:focus}));
        e.sample();
    };
    observe(time);
    const impact=time-f[83];
    let addr;
    const read=key=>{
        observe(impact+(key+.5)/48);
        addr=e.smokeVolume()||addr;
        assert(addr&&f[107]===2&&Math.floor(f[83]*48)===key);
        return Buffer.from(memory,addr,count*4);
    };
    const held=Buffer.from(read(29));
    let prev=Buffer.from(read(0)),mass=0,shadow=0;
    const change=[];
    for(let i=1;i<=57;i++){
        const now=read(i);
        let a=0,b=0;
        for(let j=0;j<count*4;j+=4){
            a+=Math.abs(prev[j]-now[j]);
            b+=prev[j]+now[j];
            if(i===49&&now[j+1]<64)shadow++;
        }
        if(i>=7)change.push(a/b);
        mass=Math.max(mass,b);
        now.copy(prev);
    }
    for(const t of [119,272,310,51,-9,2])read(t);
    assert.deepEqual(Buffer.compare(held,read(29)),0);
    change.sort((a,b)=>a-b);
    const median=change[change.length>>1],peak=change.at(-1);
    console.log('Stage',focus,'normalized density change at 48 Hz, median',median.toFixed(4),
        'peak',peak.toFixed(4),'shadowed voxels',shadow,'exact replay');
    assert(mass>12000&&shadow>600);
    assert(median<.065&&peak<.25,'Spray emitters change identity at neighbouring times');
}
