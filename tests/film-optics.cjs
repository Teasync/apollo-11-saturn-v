// Compare film and live camera geometry without allocating a GL context.
// Usage: node tests/film-optics.cjs [engine.wasm] [reference-engine.wasm]
const fs=require('node:fs'),assert=require('node:assert/strict');
const {view,edit,frames}=require('../tools/film/sequence.cjs');
function load(file){
    const wasm=new WebAssembly.Module(fs.readFileSync(file));
    const e=new WebAssembly.Instance(wasm,{env:Math}).exports;
    e.__wasm_call_ctors();e.initialize();
    const mem=e.memory.buffer,input=new Float64Array(mem,e.getInput(),24);
    return (c,w=3840,h=2160)=>{
        input.set(c);input[1]=w/h;input[2]=w;input[3]=h;
        const draws=e.sample();
        const state=new Float32Array(mem,e.getFrame(),200);
        const info=new Float64Array(mem,e.getTelemetry(),40);
        return {draws,scale:info[7]*info[9],pose:[...state.slice(0,12),...info.slice(29,32)],
            frame:Buffer.from(mem,e.getFrame(),800),telemetry:Buffer.from(mem,e.getTelemetry(),320),
            geometry:Buffer.from(mem,e.getDraws(),draws*80)};
    };
}
const main=load(process.argv[2]||'engine.wasm');
if(process.argv[3]){
    const baseline=load(process.argv[3]);
    for(let i=0;i<frames;i++){
        const c=view(i),original=baseline(c),current=main(c);
        assert.equal(current.draws,original.draws,'Draw count '+i);
        for(const key of ['geometry','frame','telemetry'])
            assert(current[key].equals(original[key]),key+' changed at widescreen frame '+i);
    }
    console.log('Matched all',frames,'16:9 camera, draw, lighting input and telemetry buffers');
}
let checks=0;
for(const s of edit){
    if(s.mode!==2||s.t0<700)continue;
    for(let i=s.start;i<s.end;i+=3){
        const control=view(i),wide=main(control).pose;
        for(const [w,h] of [[375,667],[390,844],[768,1024],[1280,720]]){
            const portrait=main(control,w,h).pose;
            for(let j=0;j<wide.length;j++){
                if(j===3||j===7)continue; // lens and aspect ratio
                assert.equal(portrait[j],wide[j],'Camera moved at '+i+' on '+w+' × '+h+' component '+j);
            }
            assert(portrait[3]>=wide[3]&&portrait[3]<1.5);
            checks++;
        }
    }
}
console.log(checks,'aspect changes in orbit preserved viewpoint and aim');
for(const s of edit.filter(s=>s.mode===2&&s.t0>700)){
    const c=view(s.start+Math.floor(s.length/2));
    let old=0;
    for(let n=20;n<=200;n++){
        c[9]=n*.01;
        const {scale}=main(c,390,844);
        assert(scale>old,'Pinch zoom reversed in '+s.name+' at '+c[9]);
        old=scale;
    }
}
console.log('All orbital pinch ranges monotonic');

