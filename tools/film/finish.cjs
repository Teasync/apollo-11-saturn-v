// Render one cut at a time, closing the isolated Chrome process and
// releasing its GPU resources at each join. A restart picks up exactly
// where the previous process stopped, following render.cjs's manifest.
// All paths and overrides have the same meanings as in render.cjs.
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const {spawn}=require('node:child_process');
const {edit,frames}=require('./sequence.cjs');
const env=process.env;
const folder=path.resolve(env.SHOTS||path.join(os.tmpdir(),'apollo-study'),env.TAG||'master');
const stride=+(env.STEP||1),lo=+(env.IN||0),hi=+(env.OUT||frames);
const cuts=env.CUTS?JSON.parse(env.CUTS):null;
const subset=env.FRAMES?JSON.parse(env.FRAMES):null;
const format=env.FORMAT||'png';
const name=n=>path.join(folder,String(n).padStart(5,'0')+'.'+format);
const log=path.join(folder,'finish.log');
const manifest=path.join(folder,'film.json');
const stamp=()=>new Date().toISOString();
const say=(...args)=>{
    const text=[stamp(),...args].join(' ');
    console.log(text);fs.appendFileSync(log,text+'\n');
};
function launch(chunk){
    return new Promise((resolve,reject)=>{
        const out=fs.openSync(log,'a');
        const child=spawn(process.execPath,[path.join(__dirname,'render.cjs')],{
            stdio:['ignore',out,out],
            env:{...env,CUTS:JSON.stringify([chunk.id])}
        });
        fs.closeSync(out);
        // Watch the last actual file write, not just Chrome's log output.
        const marks=path.join(folder,'frames.ndjson'),start=Date.now();
        let timedOut=false;
        const watch=setInterval(()=>{
            const last=fs.existsSync(marks)?Math.max(start,fs.statSync(marks).mtimeMs):start;
            if(Date.now()-last>360000){
                if(!timedOut)say('No frame for six minutes, restarting cut',chunk.id);
                child.kill(timedOut?'SIGKILL':'SIGTERM');timedOut=true;
            }
        },10000);
        child.once('exit',(code,signal)=>{clearInterval(watch);resolve(code||signal||0)});
        child.once('error',err=>{clearInterval(watch);reject(err)});
    });
}
async function finish(){
    fs.mkdirSync(folder,{recursive:true});
    const start=Date.now();
    let done=0;
    for(const s of edit){
        if(cuts&&!cuts.includes(s.id))continue;
        const request=subset?subset.filter(n=>n>=s.start&&n<s.end):
            env.PERCENT?[...new Set(env.PERCENT.split(',').map(p=>s.start+Math.round((s.length-1)*Number(p)/100)))]:
            Array.from({length:s.length},(_,i)=>i+s.start).filter(n=>n%stride===0);
        const all=request.filter(n=>n>=lo&&n<hi);
        if(!all.length)continue;
        const left=()=>all.filter(n=>!fs.existsSync(name(n)));
        let errors=0,attempts=0;
        while(true){
            const before=left();
            say('Cut',s.id,s.name,'remaining',before.length,'of',all.length,'from',before[0]??'end');
            const status=await launch(s);
            const after=left();
            if(!status&&after.length===0&&fs.existsSync(manifest))break;
            const disk=fs.statfsSync(folder);
            const size=fs.statSync(log).size,len=Math.min(size,1800);
            const tail=Buffer.alloc(len),file=fs.openSync(log,'r');
            fs.readSync(file,tail,0,len,size-len);fs.closeSync(file);
            errors=after.length<before.length?1:errors+1;
            attempts++;
            if(errors>=3||attempts>=7||disk.bavail*disk.bsize<6e9||
               /renderer, edit or engine changed/i.test(tail.toString())){
                throw Error('Failed to finish cut '+s.id+'\n'+tail);
            }
            say('Renderer stopped',status,'at',after[0]??'end','attempt',attempts);
        }
        done+=all.length;
        say('Saved cut',s.id,done,'frames through this cut,',Math.round((Date.now()-start)/1000),'seconds');
    }
    if(!done)throw Error('No frames match the selection');
    say('Render complete',done);
}
finish().catch(e=>{console.error(e);process.exitCode=1});

