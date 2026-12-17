// Trace the sonic field at the player ABI. No device, WebGL context or
// audio interface is necessary for the arrival-time and replay checks.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {camera}=require('../tools/film/capture.cjs');
const binary=fs.readFileSync(process.argv[2]||'engine.wasm');
const e=new WebAssembly.Instance(new WebAssembly.Module(binary),{env:Math}).exports;
e.__wasm_call_ctors();e.initialize();
const memory=e.memory.buffer;
const ctrl=new Float64Array(memory,e.getInput(),24),state=new Float64Array(memory,e.getTelemetry(),40);
let ptr=0;
for(let j=0;j<e.synthSteps();j++){
    assert.equal(ptr,0);
    ptr=e.synthStep(j);
}
assert.ok(ptr>0);
const frames=24000*(4*16+1+2*8+7);
const pcm=new Float32Array(memory,ptr,frames);
const snapshot=pcm.slice();
assert.equal(e.synthesize(),ptr);
assert.ok(pcm.every((x,i)=>x===snapshot[i]&&Math.abs(x)<=1));
ctrl.set(camera({0:0,1:16/9,2:1920,3:1080,19:1}));
e.sample();
const offset=e.soundPaths(),p=new Float32Array(memory,offset,40);
let samples=0;
function listen(t,mode,preset,pass=80){
    ctrl[0]=t;ctrl[4]=mode;ctrl[5]=preset;ctrl[12]=pass;
    e.sample();
    assert.equal(e.soundPaths(),offset);
    assert.ok(p.every(Number.isFinite));
    for(const k of [0,4,8,12,20,25,30,35]){
        if(!p[k+2])continue;
        assert.ok(p[k]<=t+.0001&&p[k+1]>0&&p[k+2]>0&&Math.abs(p[k+3])<=1,
            'Unphysical ray '+[t,mode,preset,pass,k,...p.slice(k,k+4)]);
        if(k===0||k===4)
            assert.ok(Math.abs(t-p[k]-p[k+1]/343-(k?.151:.133))<.00001);
    }
    ++samples;
}
const arrivals=[];
for(let preset=0;preset<8;preset++){
    const visits=[0,0,0,0];
    let first=null;
    for(let i=-45;i<731;i++){
        const t=i*.1;
        listen(t,0,preset);
        if(first===null&&state[12]>.001)first=t;
        visits.forEach((_,j)=>{if(p[j*4+2]>.0001)visits[j]++});
    }
    assert.ok(visits.every(x=>x>5)&&first!==null);
    arrivals.push(+first.toFixed(2));
}
assert.ok(arrivals[4]<-2.4&&arrivals[2]>13&&arrivals[2]-arrivals[4]>15.9);
console.log('First audible pressure threshold in mission seconds by station',arrivals.join(', '));
for(const pass of [71,80,92,112,128]){
    for(const preset of [4,5,6]){
        let front=null,near=null,plume=null;
        for(let j=-180;j<=720;j++){
            const t=pass+j/60;
            listen(t,1,preset,pass);
            if(state[36]>=0)front??=t;
            for(const k of [20,30]){
                if(p[k+2]===0)continue;
                assert.ok(p[k+4]>0&&p[k+9]<0&&p[k+5]<=p[k]);
                if(k===20)near??=t;
                else plume??=t;
            }
        }
        assert.ok(front!==null&&near!==null&&plume!==null&&front<=near&&near<=plume);
        if(pass===80&&preset===5){
            assert.ok(Math.abs(front-80.158)<.025);
            console.log('T+80 fixed camera, bow, engine plane and free jet',
                [front,near,plume].map(x=>x.toFixed(3)).join(', '));
        }
    }
}
for(let j=-20;j<=350;j++){
    for(const preset of [0,1,2,3])listen(j*.5,1,preset);
    listen(j*.5,2,0);
}
listen(2.6,0,4);
const saved=p.slice();
listen(712,2,0);
assert.ok(!p.some(x=>x!==0)&&state[12]===0);
listen(2.6,0,4);
assert.deepEqual(p,saved);
console.log(samples,'listeners verified,',frames,'samples matched after loading in steps');
