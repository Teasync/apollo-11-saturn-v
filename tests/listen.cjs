// Run the real Wasm scene and the Web Audio graph without creating a
// graphics device. This also lets a soundtrack run alongside a picture job.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright');
const {camera}=require('../tools/film/capture.cjs');
async function test(f){
    const out=path.resolve(process.env.SHOTS||process.cwd());
    fs.mkdirSync(out,{recursive:true});
    const mac=process.platform==='darwin';
    const browser=await chromium.launch({
        executablePath:process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined),
        headless:true,args:['--disable-gpu','--disable-webgl','--mute-audio']
    });
    try{
        const page=await browser.newPage(),errors=[];
        page.on('pageerror',e=>errors.push(e.message));
        page.on('console',m=>{if(['warning','error'].includes(m.type()))errors.push(m.text())});
        const wasm=fs.readFileSync(process.env.AUDIO_WASM||'engine.wasm').toString('base64');
        const voice=fs.readFileSync('assets/countdown.mp3').toString('base64');
        const source=fs.readFileSync(process.env.AUDIO_GRAPH||'web/04-sound.js','utf8');
        await page.addScriptTag({content:
            'const countdown='+JSON.stringify(voice)+';\n'+
            'const decodeBinary=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0));\n'+source});
        await page.evaluate(async({wasm,input})=>{
            const {instance}=await WebAssembly.instantiate(decodeBinary(wasm),{env:Math});
            const e=instance.exports;
            e.__wasm_call_ctors();e.initialize();
            const ctrl=new Float64Array(e.memory.buffer,e.getInput(),24);
            ctrl.set(input);e.sample();
            const state=new Float64Array(e.memory.buffer,e.getTelemetry(),40);
            window.preview={device:{e,ctrl,state},player:{audio:new Soundstage(e),setPlayback(){}}};
        },{wasm,input:camera({0:-20,1:16/9,2:1920,3:1080,19:1})});
        await f(page,out);
        assert.deepEqual(errors,[]);
    }finally{await browser.close()}
}
module.exports=f=>test(f).catch(e=>{console.error(e);process.exitCode=1});
