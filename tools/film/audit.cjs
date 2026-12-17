// Audit the sampled proxy, full render, or a decoded copy of the film.
// node tools/film/audit.cjs /path/to/master [stride] [prefix] [suffix]
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const assert=require('node:assert/strict');
const {inspect,report}=require('./continuity.cjs');
const [folder,stride='1',prefix='',ext='png']=process.argv.slice(2);
const step=+stride;
const cacheFile=path.join(folder,'.partial-inspection.json');
const reuse=process.env.PARTIAL&&process.argv.includes('--reuse')&&process.env.CHECK_HASH&&
            !prefix&&step===1&&ext==='png';
const cache=reuse&&fs.existsSync(cacheFile)?JSON.parse(fs.readFileSync(cacheFile,'utf8')):{};
const recipe=JSON.parse(fs.readFileSync(path.join(folder,'film.json'),'utf8'));
const records=path.join(folder,'frames.ndjson');
const entries=new Map(fs.existsSync(records)?fs.readFileSync(records,'utf8').trim()
    .split('\n').map(record=>{const row=JSON.parse(record);return [row.n,row]}):[]);
async function audit(){
    const summaries=[];
    let total=0;
    for(const s of recipe.edit){
        const start=Math.ceil(s.start/step)*step;
        const count=Math.ceil((s.end-start)/step);
        if(!count)continue;
        const file=n=>path.join(folder,prefix+String(n).padStart(5,'0')+'.'+ext);
        if(process.env.PARTIAL&&(!fs.existsSync(file(start+step*(count-1)))||
           (!prefix&&entries.size&&!entries.has(start+step*(count-1)))))break;
        const stamp=()=>{
            const h=crypto.createHash('sha256');
            h.update(JSON.stringify([s,recipe.recipe]));
            for(let j=0;j<count;j++){
                const n=start+j*step,stat=fs.statSync(file(n),{bigint:true});
                h.update(JSON.stringify(entries.get(n))+':'+stat.mtimeNs+':'+stat.ctimeNs+':'+stat.ino+':'+stat.size);
            }
            return h.digest('hex');
        };
        const key0=reuse?stamp():null;
        if(reuse&&cache[s.id]?.stamp===key0){
            summaries.push(cache[s.id].summary);
            total+=count;
            console.log(s.id,'Previously verified',count);
            continue;
        }
        const proxy=await inspect(folder,prefix,start,count,5,ext,step);
        const stats=report(proxy),d=stats.delta,b=stats.light,i=stats.impulse;
        const key=(stat)=>stat?stat.peak.toFixed(2)+'@'+stat.where:'-';
        let bytes=0;
        if(entries.size&&!prefix)for(let j=0;j<count;j++){
            const n=start+j*step;
            const rec=entries.get(n);
            assert.ok(rec&&rec.id===s.id&&Number.isFinite(rec.met)&&rec.pixel[3]===255,'missing exposure '+n);
            const name=file(n);
            assert.equal(fs.statSync(name).size,rec.bytes,'size at '+n);
            if(process.env.CHECK_HASH){
                const hash=crypto.createHash('sha256').update(fs.readFileSync(name)).digest('hex');
                assert.equal(hash,rec.hash,'SHA256 of frame '+n);
            }
            assert.equal(rec.k,recipe.recipe.samples||s.samples);
            bytes+=rec.bytes;
        }
        total+=count;
        console.log(s.id,b.min.toFixed(1)+'-'+b.peak.toFixed(1),key(d),key(stats.luminance),key(i));
        summaries.push({id:s.id,bytes,...stats});
        if(reuse&&stamp()===key0){
            cache[s.id]={stamp:key0,summary:summaries.at(-1)};
            const temp=cacheFile+'.'+process.pid;
            fs.writeFileSync(temp,JSON.stringify(cache));
            fs.renameSync(temp,cacheFile);
        }
    }
    if(!process.env.PARTIAL)assert.equal(total,Math.ceil(recipe.edit.at(-1).end/step));
    fs.writeFileSync(path.join(folder,(prefix||'frame')+'-audit.json'),JSON.stringify(summaries,null,2));
    console.log('Verified',total,'frames across',summaries.length,'shots');
}
audit().catch(e=>{console.error(e);process.exitCode=1});

