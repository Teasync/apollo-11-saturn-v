// Independent PQ pass. The capture, shutter path, samples and film edit are
// shared with the SDR render. One browser per cut limits lifetime of GPU
// resources. Interrupted shots resume at a verified plate boundary.
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const {spawn}=require('node:child_process');
const assert=require('node:assert/strict');
const crypto=require('node:crypto');
const {prepare,transfer,stages}=require('./transport.cjs');
const {arm,shutter,expose}=require('../capture.cjs');
const {edit,fps,frames,view}=require('../sequence.cjs');
const env=process.env;
const tag=env.TAG||'print-pq';
const dir=path.resolve(env.SHOTS||path.join(os.tmpdir(),'apollo-study'),tag);
const log=path.join(dir,'finish.log'),manifest=path.join(dir,'film.json');
const player=env.PLAYER_PATH||path.resolve(__dirname,'../../../Apollo-11-Cinema.html');
const plates=env.PLATES||path.join(dir,'..','plates');
const {SDR_REF:sdr}=env;
const reference=sdr?JSON.parse(fs.readFileSync(path.join(sdr,'film.json'),'utf8')):null;
const retakes=reference?.recipe.retakes;
const revised=id=>!!retakes?.cuts.includes(id);
const sha=data=>crypto.createHash('sha256').update(data).digest('hex');
const file=(n,ext='pqa')=>path.join(dir,String(n).padStart(5,'0')+'.'+ext);
const wanted=env.FRAMES?JSON.parse(env.FRAMES):null;
const first=+(env.IN||0),last=+(env.OUT||frames),every=+(env.STEP||1);
const filt=env.CUTS?JSON.parse(env.CUTS):null;
const size=(env.FILM_SIZE||'3840x2160').split('x').map(Number);
const [w,h]=size,override=+(env.SAMPLES||0);
const todo=s=>Array.from({length:s.length},(_,i)=>s.start+i)
    .filter(n=>n>=first&&n<last&&(wanted?wanted.includes(n):(n-s.start)%every===0));
function say(...args){
    const line=[new Date().toISOString(),...args].join(' ');
    console.log(line);
    fs.appendFileSync(log,line+'\n');
}
function exists(n){
    if(!fs.existsSync(file(n,'json'))||!fs.existsSync(file(n)))return false;
    const q=JSON.parse(fs.readFileSync(file(n,'json'),'utf8'));
    assert(q.n===n&&fs.statSync(file(n)).size===q.bytes,'Incomplete PQ frame '+n);
    return true;
}
function publish(dest,data){
    const tmp=dest+'.part';
    fs.writeFileSync(tmp,data);fs.renameSync(tmp,dest);
}
// The per-frame JSON is the last write. An interrupted worker can leave
// the tail of either journal ahead of it. Discard only uncommitted rows
// so retrying a pair cannot create a duplicate frame in the still index.
function recover(folder,committed,eligible){
    const log=path.join(folder,'frames.ndjson');
    if(!fs.existsSync(log))return;
    const data=fs.readFileSync(log,'utf8');
    let end=data.lastIndexOf('\n')+1;
    if(end){
        const from=data.lastIndexOf('\n',end-2)+1;
        const row=JSON.parse(data.slice(from,end));
        if(eligible(row.id)&&!committed(row.n))end=from;
    }
    if(end<data.length)publish(log,data.slice(0,end));
}
function resume(){
    const done=n=>{
        assert(fs.existsSync(file(n)),'Missing PQ plate '+n+' or wrong render directory');
        return fs.existsSync(file(n,'json'));
    };
    recover(dir,done,()=>true);
    if(retakes)recover(sdr,done,revised);
}
function guard(){
    const disk=fs.statfsSync(dir);
    if(disk.bavail*disk.bsize<7.5e9)throw Error('Low disk space');
}
function inputs(){
    assert(fs.existsSync(plates),'Compile plates.cpp and set PLATES');
    const html=fs.readFileSync(player);
    for(const stage of stages)assert(html.includes(JSON.stringify(stage)),'Shader changed since standalone build');
    const recipe={engine:sha(html),width:w,height:h,fps,q:3,samples:override,msaa:true,format:'pqa'};
    for(const name of ['../sequence.cjs','../capture.cjs','print.glsl','transport.cjs','render.cjs','plates.cpp'])
        recipe[name]=sha(fs.readFileSync(path.join(__dirname,name)));
    if(sdr){
        const prev=reference;
        assert.deepEqual(prev.edit,edit);
        for(const key of ['engine','width','height','fps','q','samples','msaa'])
            assert.equal(recipe[key],prev.recipe[key],'SDR and HDR inputs differ at '+key);
        assert.equal(prev.recipe.shutter,recipe['../capture.cjs']);
        assert.equal(prev.recipe.edit,recipe['../sequence.cjs']);
        if(retakes){
            assert(env.RETAKE_PLAYER,'Provide the standalone player for retakes');
            const update=fs.readFileSync(env.RETAKE_PLAYER);
            assert.equal(sha(update),retakes.engine,'Retake engine changed');
            for(const stage of stages)assert(update.includes(JSON.stringify(stage)));
            recipe.retakes=retakes;
        }
    }
    if(!fs.existsSync(manifest))publish(manifest,JSON.stringify({recipe,edit},null,2));
    assert.deepEqual(JSON.parse(fs.readFileSync(manifest,'utf8')),{recipe,edit},'Render inputs changed');
}
function pack(buffer,n){
    return new Promise((resolve,reject)=>{
        const tmp=file(n)+'.part';
        const child=spawn(plates,['pack',String(w),String(h),tmp],{stdio:['pipe','pipe','inherit']});
        let result='';
        child.stdout.on('data',data=>result+=data);
        child.once('error',reject);child.stdin.once('error',reject);
        child.once('close',code=>{
            try{
                if(code)throw Error('Plate compression failed at '+n);
                const metrics=JSON.parse(result);
                assert(metrics.average>=0&&metrics.average<=metrics.fall+.0001&&metrics.peak>1&&metrics.peak<=1000.01);
                const stored=fs.readFileSync(tmp);
                assert(stored.length>24&&stored.toString('ascii',0,4)==='PQA1');
                assert.equal(stored.readUInt32LE(16),metrics.crc);
                fs.renameSync(tmp,file(n));
                resolve({...metrics,hash:sha(stored),bytes:stored.length});
            }catch(error){reject(error)}
        });
        child.stdin.end(buffer);
    });
}
async function capture(page,id){
    const s=edit[id],jobs=todo(s).filter(n=>!exists(n)),k=override||s.samples;
    if(!jobs.length)return;
    const src=sdr?new Map(fs.readFileSync(path.join(sdr,'frames.ndjson'),'utf8').trim()
        .split('\n').map(line=>{const r=JSON.parse(line);return [r.n,r]})):null;
    const info=await arm(page,w,h,3,true);
    assert(info.msaa);
    const proof=await prepare(page);
    console.log(info.renderer,'PQ scale at',proof.points,'levels, worst error',proof.error,'steps');
    // A single CPU worker compresses the last frame while the GPU renders
    // the next one. Never retain a queue of uncompressed 4K pictures.
    let previous=Promise.resolve(),written=0,stalled=null;
    try{
        for(const n of jobs){
            guard();
            if(stalled)throw stalled;
            const start=Date.now(),controls=shutter(k).map(ray=>view(n,ray.offset));
            const pair=revised(id);
            const {pixel,draws,render,data,queue,encode}=await expose(page,n,controls,pair?'png':'none',s.lens);
            const met=view(n)[0];
            if(src&&!pair){
                const ref=src.get(n);
                assert(ref&&ref.id===id&&ref.met===met&&ref.draws===draws&&ref.k===k,
                    'Reference and PQ cameras diverged at '+n);
                const drift=Math.max(...ref.pixel.map((v,i)=>Math.abs(v-pixel[i])));
                assert(drift<=3,'SDR check pixel drift '+drift+' at '+n);
            }
            const buffer=await transfer(page,w,h);
            await previous;
            if(stalled)throw stalled;
            let logRow;
            if(pair){
                const png=Buffer.from(data,'base64');
                assert.equal(png.toString('hex',0,8),'89504e470d0a1a0a');
                assert.equal(png.readUInt32BE(16),w);
                assert.equal(png.readUInt32BE(20),h);
                assert.equal(png.toString('hex',png.length-8),'49454e44ae426082');
                assert(png.length>w*h*.11);
                const dest=path.join(sdr,path.basename(file(n,'png')));
                // If a job ends after the first write and before the PQ
                // plate is committed, re-expose the pair on the next run.
                publish(dest,png);
                logRow={n,id,k,met,pixel,draws,render,queue,encode,ms:Date.now()-start,
                    bytes:png.length,hash:sha(png),engine:retakes.engine};
            }
            const submitted=Date.now();
            previous=pack(buffer,n).then(record=>{
                const summary={n,id,met,k,pixel,draws,render,ms:submitted-start,pack:Date.now()-submitted,...record};
                if(pair)fs.appendFileSync(path.join(sdr,'frames.ndjson'),JSON.stringify(logRow)+'\n');
                fs.appendFileSync(path.join(dir,'frames.ndjson'),JSON.stringify(summary)+'\n');
                publish(file(n,'json'),JSON.stringify(summary));
                if(++written<=2||written%5===0||written===jobs.length)console.log('PQ',n,
                    'ms',summary.ms,'pack',summary.pack,'max',Math.round(record.peak),'avgMax',Math.round(record.fall),
                    record.bytes,'bytes',written,'of',jobs.length);
            }).catch(e=>stalled=e);
        }
    }finally{await previous}
    if(stalled)throw stalled;
}
function launch(s){
    return new Promise((resolve,reject)=>{
        const out=fs.openSync(log,'a'),start=Date.now(),marks=path.join(dir,'frames.ndjson');
        const child=spawn(process.execPath,[__filename,String(s.id)],{
            stdio:['ignore',out,out],env:{...env,PLAYER_PATH:revised(s.id)?env.RETAKE_PLAYER:player}});
        fs.closeSync(out);
        let overdue=false;
        const watchdog=setInterval(()=>{
            const latest=fs.existsSync(marks)?Math.max(start,fs.statSync(marks).mtimeMs):start;
            if(Date.now()-latest>360000){
                child.kill(overdue?'SIGKILL':'SIGTERM');
                overdue=true;
            }
        },5000);
        child.once('error',err=>{clearInterval(watchdog);reject(err)});
        child.once('exit',(code,signal)=>{clearInterval(watchdog);resolve(code||signal||0)});
    });
}
async function finish(){
    fs.mkdirSync(dir,{recursive:true});inputs();resume();
    let total=0;
    for(const s of edit){
        if(filt&&!filt.includes(s.id))continue;
        const all=todo(s);
        if(!all.length)continue;
        total+=all.length;
        const left=()=>all.filter(n=>!exists(n));
        let failures=0,tries=0;
        while(left().length){
            guard();
            const prev=left();
            say('PQ cut',s.id,s.name,'remaining',prev.length,'of',all.length,'starting',prev[0]);
            const result=await launch(s);
            if(result)resume();
            const rest=left();
            if(!rest.length&&!result)break;
            if(!rest.length)throw Error('Browser ended with an error after writing cut '+s.id);
            failures=rest.length<prev.length?1:failures+1;
            if(failures>=3||++tries>=7)throw Error('PQ render stopped at frame '+rest[0]+'. See '+log);
            say('Retry after',result,'at',rest[0]);
        }
    }
    assert(total>0);
    say('PQ render complete',total,'frames');
}
if(require.main!==module)module.exports={recover};
else if(process.argv[2]===undefined)finish().catch(error=>{console.error(error);process.exitCode=1});
else require('../../../tests/browser.cjs')(page=>capture(page,Number(process.argv[2])));
