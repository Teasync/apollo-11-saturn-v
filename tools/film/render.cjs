// Single-process resumable WebGL film camera. Start in the repository root
// with PLAYER_PATH pinned to a frozen copy of the player. The master folder
// can be rebuilt shot by shot. Incompatible frames are never silently mixed.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {arm,shutter,expose}=require('./capture.cjs');
const {edit,view,fps,frames}=require('./sequence.cjs');
const assert=require('node:assert/strict');
const env=process.env;
const [width,height]=(env.FILM_SIZE||'3840x2160').split('x').map(Number);
const q=Number(env.Q||3),samples=Number(env.SAMPLES||0);
const format=env.FORMAT||'png',msaa=!env.NO_MSAA;
const start=Number(env.IN||0),limit=Number(env.OUT||frames);
const stride=Number(env.STEP||1);
const selected=env.CUTS?JSON.parse(env.CUTS):null;
const selection=env.FRAMES?JSON.parse(env.FRAMES):null;
const instants=env.PERCENT?env.PERCENT.split(',').map(Number):null;
const tag=env.TAG||'master';
const controls=env.PLAYER_PATH||path.resolve(__dirname,'../../index.html');
const sha=bytes=>crypto.createHash('sha256').update(bytes).digest('hex');
const recipe={
    engine:sha(fs.readFileSync(controls)),
    shutter:sha(fs.readFileSync(path.join(__dirname,'capture.cjs'))),
    edit:sha(fs.readFileSync(path.join(__dirname,'sequence.cjs'))),
    version:sha(fs.readFileSync(__filename)),
    width,height,fps,q,samples,msaa,format
};
function validate(name){
    const stat=fs.statSync(name);
    const file=fs.openSync(name,'r');
    const b=Buffer.alloc(32);
    try{
        if(format==='png'){
            fs.readSync(file,b,0,24,0);
            assert.equal(b.toString('hex',0,8),'89504e470d0a1a0a');
            assert.equal(b.readUInt32BE(16),width);
            assert.equal(b.readUInt32BE(20),height);
            fs.readSync(file,b,0,8,stat.size-8);
            assert.equal(b.toString('hex',0,8),'49454e44ae426082');
        }else assert(stat.size>1024);
    }finally{fs.closeSync(file);}
}
function save(name,bytes,check=false){
    const tmp=name+'.'+process.pid+'.part';
    fs.writeFileSync(tmp,bytes);
    if(check)validate(tmp);
    fs.renameSync(tmp,name);
}
const file=n=>String(n).padStart(5,'0')+'.'+format;
const jobs=[];
for(const s of edit){
    if(selected&&!selected.includes(s.id))continue;
    const f=selection?selection.filter(n=>n>=s.start&&n<s.end):
        instants?[...new Set(instants.map(p=>s.start+Math.round((s.length-1)*p/100)))]:
        Array.from({length:s.length},(_,i)=>s.start+i).filter(n=>n%stride===0);
    for(const n of f)if(n>=start&&n<limit)jobs.push({s,n});
}
assert(jobs.length>0&&['png','jpg'].includes(format));
require('../../tests/browser.cjs')(async(page,out)=>{
    const folder=path.resolve(out,tag);
    fs.mkdirSync(folder,{recursive:true});
    const manifest=path.join(folder,'film.json');
    if(fs.existsSync(manifest)){
        const previous=JSON.parse(fs.readFileSync(manifest,'utf8'));
        assert.deepEqual(previous.recipe,recipe,'The renderer, edit or engine changed. Use a new TAG.');
    }else save(manifest,JSON.stringify({recipe,edit},null,2));
    const info=await arm(page,width,height,q,msaa);
    if(msaa)assert(info.msaa,'Multisampling unavailable');
    console.log('Renderer',info);
    const pending=jobs.filter(({n})=>{
        const f=path.join(folder,file(n));
        if(!fs.existsSync(f))return true;
        validate(f);
        return false;
    });
    const log=path.join(folder,'frames.ndjson');
    console.log(folder,'frames',pending.length,'of',jobs.length);
    let last=-1,completed=0;
    const clock=Date.now();
    for(const {s,n} of pending){
        if(s.id!==last){
            last=s.id;
            console.log(new Date().toISOString(),'Cut',s.id,s.name,'MET',s.t0,s.t1);
        }
        const disk=fs.statfsSync(folder);
        if(disk.bavail*disk.bsize<6e9)throw Error('Less than 6 GB of free disk at frame '+n);
        const start=Date.now(),k=samples||s.samples;
        const controls=shutter(k).map(({offset})=>{
            const key=view(n,offset);key[13]=q;return key;
        });
        const lens=samples?{...s.lens,ice:Math.min(samples,s.lens.ice)}:s.lens;
        const {data,pixel,queue,render,encode,draws}=await expose(page,n,controls,format,lens);
        const buffer=Buffer.from(data,'base64');
        if(format==='png'&&buffer.length<width*height*.11)throw Error('Underfilled frame '+n);
        const dest=path.join(folder,file(n));
        save(dest,buffer,true);
        const elapsed=Date.now()-start;
        const stamp={n,id:s.id,met:view(n)[0],k,pixel,ms:elapsed,render,queue,encode,
            draws,bytes:buffer.length,hash:sha(buffer)};
        fs.appendFileSync(log,JSON.stringify(stamp)+'\n');
        completed++;
        if(instants||completed<=3||completed%6===0||completed===pending.length){
            console.log(n,'samples',k,'ms',elapsed,'bytes',buffer.length,'done',completed,
                'of',pending.length,'elapsed',Math.round((Date.now()-clock)/1000),'s');
        }
    }
    console.log('All frames saved',pending.length);
});
