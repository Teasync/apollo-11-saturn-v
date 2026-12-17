// Make a second print from a locked cut list. Unchanged exposures are
// hard links so the first pass is preserved without duplicating the film.
// hdr/render.cjs writes the selected shots in BOTH color spaces directly
// from the same floating-point shutter integration.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const assert=require('node:assert/strict');
const {edit,frames}=require('./sequence.cjs');
const sha=bytes=>crypto.createHash('sha256').update(bytes).digest('hex');
const read=f=>fs.readFileSync(f,'utf8');
const plate=n=>String(n).padStart(5,'0')+'.png';
function prepare(first,assembly,player,cuts){
    const orig=JSON.parse(read(path.join(first,'film.json')));
    assert.deepEqual(edit,orig.edit);
    assert.equal(orig.recipe.format,'png');
    assert.equal(orig.recipe.samples,0);
    assert.equal(orig.recipe.q,3);
    assert(!orig.recipe.retakes);
    assert(cuts.length&&cuts.every(id=>Number.isInteger(id)&&edit[id]));
    assert.equal(new Set(cuts).size,cuts.length);
    assert(!fs.existsSync(assembly),'Choose an unused assembly directory');
    const retakes={engine:sha(fs.readFileSync(player)),cuts:[...cuts].sort((a,b)=>a-b)};
    const recipe={...orig.recipe,retakes};
    const matching=new Map(read(path.join(first,'frames.ndjson')).trim().split('\n')
        .map(line=>{const row=JSON.parse(line);return [row.n,row]}));
    assert.equal(matching.size,frames);
    const keep=[];
    for(const cut of edit){
        if(cuts.includes(cut.id))continue;
        for(let i=cut.start;i<cut.end;i++){
            const f=path.join(first,plate(i)),row=matching.get(i);
            assert.equal(row.id,cut.id);
            assert.equal(row.k,cut.samples);
            assert(fs.lstatSync(f).isFile()&&fs.statSync(f).size===row.bytes);
            keep.push(row);
        }
    }
    const temp=assembly+'.'+process.pid+'.part';
    fs.mkdirSync(temp);
    for(const row of keep)fs.linkSync(path.join(first,plate(row.n)),path.join(temp,plate(row.n)));
    fs.writeFileSync(path.join(temp,'film.json'),JSON.stringify({recipe,edit},null,2));
    fs.writeFileSync(path.join(temp,'frames.ndjson'),keep.map(r=>JSON.stringify(r)+'\n').join(''));
    fs.renameSync(temp,assembly);
    console.log(keep.length,'frames carried forward,',frames-keep.length,'new exposures in',retakes);
}
if(require.main===module){
    const [first,assembly,player,list]=process.argv.slice(2);
    prepare(first,assembly,player,JSON.parse(list));
}
module.exports={prepare};
