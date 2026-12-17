// Exercise the real C++ camera on the JS shutter clock without a WebGL
// context. Verify symmetry, tracking limits, repeatability and cancellation.
// Usage: node tests/shutter.cjs [engine.wasm]
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'..');
const {view,frames,at}=require('../tools/film/sequence.cjs');
const {shutter}=require('../tools/film/capture.cjs');
const mockProgress={style:{setProperty(){},removeProperty(){}}};
const code=['06-lens','06-stills'].map(name=>fs.readFileSync(path.join(root,'web',name+'.js'),'utf8')).join('\n');
const {Player,stops,pattern,windowAt,measure}=new Function('$',
    'const minTime=-60,endTime=15543; class FlightPlayer{};\n'+code+
    '\nreturn {Player:FlightPlayer,stops:shutterStops,pattern:opticalPattern,windowAt:shutterWindow,measure:exposureTime};'
)(()=>mockProgress);
for(const n of [16,32,48]){
    const rays=pattern(n),film=shutter(n);
    const xs=new Set(),ys=new Set();
    for(let i=0;i<n;i++){
        const r=rays[i];
        xs.add(r.x);ys.add(r.y);
        assert.equal(r.x,film[i].x);assert.equal(r.y,film[i].y);
        assert(Math.hypot(r.lx,r.ly)<1.1);
    }
    for(const k of ['x','y','lx','ly']){
        assert(Math.abs(rays.reduce((sum,r)=>sum+r[k],0))<1e-12);
    }
    assert.equal(xs.size,n);assert.equal(ys.size,n);
}
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(
    process.argv[2]||path.join(root,'engine.wasm'))),{env:Math}).exports;
e.__wasm_call_ctors();e.initialize();
const memory=e.memory.buffer;
const ctrl=new Float64Array(memory,e.getInput(),24),state=new Float64Array(memory,e.getTelemetry(),40);
const frame=new Float32Array(memory,e.getFrame(),200);
const logs=[];
const gpu={e,ctrl,state,frame,memory,hdr:true,linear:true,w:3840,h:2160,
    draws:new Int32Array(memory,e.getDraws(),128*20),
    matrices:Array.from({length:128},(_,i)=>new Float32Array(memory,e.getDraws()+i*80,16)),
    g:{fenceSync:()=>({}),clientWaitSync:()=>1,deleteSync(){},flush(){}},
    focusLens(){return {focus:0,iris:4.5,height:.025}},
    render(q){
        assert(e.lensSample(q.lx,q.ly,q.iris,q.height,q.focus)>0);
        assert(frame.every(Number.isFinite));
        assert(state.every(Number.isFinite));
        logs.push({t:ctrl[0],q,a:[...frame.slice(0,12)]});
    }};
const p=Object.assign(new Player(),{c:ctrl,gpu,state,pointers:new Map(),playing:false,
    quality:'cinema',aperture:0,shutter:0,toast(){},downloadStill(){this.saved=(this.saved||0)+1}});
function set(c){
    p.cancelStill();
    ctrl.set(c);ctrl[1]=gpu.w/gpu.h;ctrl[2]=gpu.w;ctrl[3]=gpu.h;ctrl[19]=0;
    p.time=c[0];gpu.count=e.sample();logs.length=0;
    p.startStill();
}
const rates=[],instant=[];
for(let i=0;i<frames;i++){
    set(view(i));
    const before=frame.slice(),s=p.still;
    assert.equal(s.n,32);
    const time=measure(gpu,s);
    assert(time>=0&&time<=1/48);
    if(!time)instant.push(i);else rates.push(1/time);
    assert.deepEqual(s.control,ctrl);
    assert.deepEqual(s.readings,state);
    assert.deepEqual(before,frame);
}
rates.sort((a,b)=>a-b);
console.log('Automatic shutter across',frames,'frames. Reciprocals',rates[0],rates.at(-1),'frozen',instant);
assert.equal(instant.length,0);
console.log('Shortened',rates.filter(r=>r>48.01).length,'shutters for scene motion');
assert(rates.at(-1)>96);
for(const pass of [20,66.3,83,162.3,460.62]){
    const c=view(780);c[4]=1;c[5]=5;c[12]=pass;
    const samples=[];
    for(let i=-4;i<=4;i++){
        c[0]=pass+i*.02;
        set(c);
        samples.push(Math.round(1/measure(gpu,p.still)));
    }
    console.log('Fixed station at',pass,samples.join(' '));
}
function expose(c,speed,iris,quality='cinema'){
    Object.assign(p,{quality,shutter:speed,aperture:iris});
    set(c);
    const s=p.still;
    assert(s&&s.n<=48);
    for(let i=0;i<s.n;i++){
        p.refine(s.at+i+1);
        assert.equal(p.time,c[0]);assert.equal(s.i,i+1);
        assert.deepEqual(s.readings,state);assert.deepEqual(s.control,ctrl);
    }
    const d=s.duration;
    if(speed>0)assert(Math.abs(d-1/speed)<1e-12);
    else if(speed<0||quality==='high')assert.equal(d,0);
    if(iris)assert.equal(iris,s.lens.iris);
    let mean=0,weights=0;
    for(const [i,{t,q}] of logs.entries()){
        if(i&&d>0)assert(t>logs[i-1].t);
        mean+=t/s.n;weights+=q.weight;
        assert(t>=p.time-d*.5&&t<=p.time+d*.5);
        assert.equal(q.first,i===0);assert.equal(q.last,i===s.n-1);
        assert.equal(q.ice,d?3:1);
        assert.equal(q.step,d/s.n);
    }
    assert(Math.abs(mean-p.time)<2e-10);
    assert(Math.abs(weights-1)<1e-14);
    return logs.slice();
}
for(const n of [18,321,464,583,672,787,931,969,1312,1541,1698,1824,2012,2295,2616,2712,2879]){
    const c=view(n);
    const before=expose(c,0,0);
    expose(view(n>1000?582:2799),48,8);
    assert.deepEqual(before,expose(c,0,0),at(n).name+' did not replay');
    for(const [speed] of stops)expose(c,speed,5.6,'high');
    assert.equal(expose(c,0,0,'high').length,4);
    assert.equal(expose(c,-1,0).length,16);
}
for(const time of [-60,15543]){
    p.time=time;p.shutter=48;
    assert.equal(windowAt(p),0);
}
p.quality='cinema';p.shutter=48;
set(view(581));p.still.save=true;
p.refine(p.still.at+1);
assert(p.still.fence);
p.aperture=2.8;p.refine(p.still.at+2);
assert(!p.still&&!p.saved);
set(view(581));p.still.save=true;
while(p.still.i<p.still.n)p.refine(p.still.at+1);
assert.equal(p.saved,1);
console.log('Stable telemetry, centered shutter, independent aperture, replay and cancellation passed');
