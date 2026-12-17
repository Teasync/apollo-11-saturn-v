// Numeric checks for the lossless PQ transport and a short UHD color chart.
// SHOTS must contain the completed audio under mix/. Set PLATES to the
// executable compiled from tools/film/hdr/plates.cpp and FFMPEG to FFmpeg.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {execFileSync,spawnSync}=require('node:child_process');
const assert=require('node:assert/strict');
const {card,pqUnit}=require('../tools/film/hdr/transport.cjs');
const {edit}=require('../tools/film/sequence.cjs');
const {SHOTS,PLATES='plates',PY='python3',FFMPEG='ffmpeg'}=process.env;
const work=fs.mkdtempSync(path.join(SHOTS,'check-pq-'));
console.log('Calibration',work);
// Either output can be interrupted mid-line, after a complete journal
// row, or after the commit record. Only a retake can roll back an SDR row.
{
    const {recover}=require('../tools/film/hdr/render.cjs');
    const journal=path.join(work,'frames.ndjson');
    const earlier='{"n":1210,"id":17}\n',current='{"n":530,"id":7}\n';
    const update=id=>id===7;
    for(const [data,done,target] of [
        [earlier,false,earlier],[earlier+current.slice(0,9),false,earlier],
        [earlier+current,false,earlier],[earlier+current,true,earlier+current],
        [current,false,'']
    ]){
        fs.writeFileSync(journal,data);
        recover(work,n=>n===530&&done,update);
        recover(work,n=>n===530&&done,update);
        assert.equal(fs.readFileSync(journal,'utf8'),target);
    }
}
const call=(args,input)=>execFileSync(PLATES,args.map(String),{input,maxBuffer:65e6});
const hex=b=>crypto.createHash('sha256').update(b).digest('hex');
const limit=pqUnit(1000);
const w=3840,h=2160;
function value(n){
    const p=pqUnit(n)/limit;
    const rg=Math.round(p*2047),b=Math.round(p*1023);
    return [rg>>3,rg>>3,b>>2,(rg&7)|((rg&7)<<3)|((b&3)<<6)];
}
// Physically calibrated columns plus a ramp and saturated channels.
function make(index){
    const b=Buffer.alloc(4*w*h);
    const pixels=Buffer.alloc(w*4);
    for(const [i,n] of card.entries()){
        const code=Buffer.from(value(n));
        pixels.fill(code,4*w*i/card.length,4*w*(i+1)/card.length);
    }
    const ramp=Buffer.alloc(4*w);
    for(let x=0;x<w;x++)ramp.set(value((x/(w-1))**3*1000),x*4);
    const color=[Buffer.from([255,0,0,7]),Buffer.from([0,255,0,56]),Buffer.from([0,0,255,192])];
    for(let j=0;j<h;j++){
        const row=b.subarray(j*w*4,(j+1)*w*4);
        if(j<h/3){
            for(let k=0;k<3;k++)row.fill(color[(k+index)%3],k*4*w/3,(k+1)*4*w/3);
        }else row.set(j<h*.55?ramp:pixels);
    }
    return b;
}
const args=(c,w,h,file)=>[c,w,h,path.join(work,file)];
for(const [i,size] of [[0,1],[1,101],[2,339]]){
    const file='test'+i+'.pqa';
    const input=crypto.randomBytes(size*size*4);
    call(args('pack',size,size,file),input);
    assert.ok(input.equals(call(args('raw',size,size,file))));
    const path1=path.join(work,file),damaged=fs.readFileSync(path1);
    damaged[damaged.length-4]^=4;
    fs.writeFileSync(path1,damaged);
    const test=spawnSync(PLATES,args('check',size,size,file).map(String));
    assert.notEqual(test.status,0,'Unreadable compressed data accepted');
}
// A subset can include non-adjacent exposures inside the same shot.
// The full audit must still reject the unfinished cut.
{
    const folder=path.join(work,'sparse');
    fs.mkdirSync(folder);
    const manifest={recipe:{format:'pqa',fps:24,samples:1,width:100,height:45},edit};
    const list=[];
    for(const n of [25,26,43,84,130,131,150]){
        const prefix=path.join(folder,String(n).padStart(5,'0'));
        const bytes=Buffer.alloc(100*45*4,n);
        const info=JSON.parse(call(['pack',100,45,prefix+'.pqa'],bytes));
        const payload=fs.readFileSync(prefix+'.pqa');
        const id=edit.find(s=>s.start<=n&&s.end>n).id;
        const row=JSON.stringify({n,id,k:1,...info,hash:hex(payload),bytes:payload.length});
        fs.writeFileSync(prefix+'.json',row);list.push(row);
    }
    fs.writeFileSync(path.join(folder,'film.json'),JSON.stringify(manifest));
    fs.writeFileSync(path.join(folder,'frames.ndjson'),list.join('\n')+'\n');
    const audit=[path.join(__dirname,'../tools/film/hdr/audit.py'),folder,'--hash','--decode'];
    const report=execFileSync(PY,[...audit,'--partial'],{encoding:'utf8'});
    assert.equal(JSON.parse(report.trim().split('\n').at(-1)).frames,list.length);
    assert.notEqual(spawnSync(PY,audit).status,0);
    console.log('Non-contiguous HDR checks passed. The full audit rejects the incomplete set.');
    if(process.argv.includes('--sparse'))process.exit(0);
}
const prev=[];
for(let i=0;i<2;i++){
    const file='ramp'+i+'.pqa';
    const input=make(i);
    const stats=JSON.parse(call(args('pack',w,h,file),input));
    assert.equal(stats.peak,1000);
    assert(stats.fall>250&&stats.fall<700);
    assert.deepEqual(JSON.parse(call(args('check',w,h,file))),stats);
    assert.ok(call(args('raw',w,h,file)).equals(input),'Lossy raw plates');
    const rgb=call(args('rgb',w,h,file));
    for(const [k,n] of card.entries()){
        const code=Math.round(pqUnit(n)*65535);
        for(let plane=0;plane<3;plane++){
            const test=rgb.readUInt16LE(2*(plane*w*h+Math.round(w*(k+.5)/card.length)));
            assert(Math.abs(test-code)<26,'Bad RGB code '+test+' expected '+code);
        }
    }
    const data=fs.readFileSync(path.join(work,file));
    prev.push({file,stats:{...stats,hash:hex(data),bytes:data.length}});
}
const first=84,last=108;
const lines=[];
for(let n=first;n<last;n++){
    const name=String(n).padStart(5,'0');
    const p=prev[+(n>=96)];
    fs.linkSync(path.join(work,p.file),path.join(work,name+'.pqa'));
    const row=JSON.stringify({n,...p.stats});
    fs.writeFileSync(path.join(work,name+'.json'),row);lines.push(row);
}
fs.writeFileSync(path.join(work,'film.json'),JSON.stringify({recipe:{width:w,height:h,fps:24,format:'pqa'},edit}));
fs.writeFileSync(path.join(work,'frames.ndjson'),lines.join('\n')+'\n');
const out=path.join(work,'probe.mp4');
const params=['--first',first,'--last',last,'--profile','hdr'].map(String);
const run=(name,args)=>execFileSync(PY,[path.join(__dirname,'../tools/film',name+'.py'),work,...args,...params],{stdio:'inherit'});
run('encode',[path.join(SHOTS,'mix'),out,'--preset','fast','--threads','3','--hash']);
run('verify',[out,'--compare','--json',path.join(work,'response.json')]);
const decoded=execFileSync(FFMPEG,['-v','error','-i',out,'-frames:v','1','-pix_fmt','yuv420p10le',
    '-f','rawvideo','-'],{maxBuffer:30e6});
for(const [k,n] of card.entries()){
    const code=Math.round(64+876*pqUnit(n));
    const test=decoded.readUInt16LE(2*(128*w+Math.round(w*(k+.5)/card.length)));
    assert(Math.abs(test-code)<=2,'Wrong decoded luma at '+n+' nits, '+test+' vs '+code);
}
console.log('UHD PQ transfer and HEVC signal values verified');
