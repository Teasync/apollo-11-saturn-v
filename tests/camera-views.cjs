// Pure JS verification, deliberately independent of WebGL.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const crypto=require('node:crypto');
const {at,view,frames,fps}=require('../tools/film/sequence.cjs');
const {picks,sections,stamp,present,template}=require('../tools/site/shots.cjs');
const root=path.resolve(__dirname,'..');
const read=file=>fs.readFileSync(path.resolve(root,file),'utf8');
const load=new Function('location',read('web/05-film-clock.js')+'\n'+read('web/05-film-views.js')+
    '\nreturn {filmIndex,fromFilm,releaseFilmCamera}');
for(const search of ['','?frame=','?frame=-1','?frame='+frames,'?frame=3.24','?frame=NaN','?frame=1e3']){
    const api=load({search});
    assert.equal(api.filmIndex,null);
    api.fromFilm(Object.freeze({}));
}
for(let n=0;n<frames;n++){
    const api=load({search:'?frame='+n+'&via=shots'});
    const data={presets:[0,0,0],c:new Float64Array(24),rate:1};
    api.fromFilm(data);
    const v=view(n),cut=at(n);
    assert.equal(api.filmIndex,n);
    assert.equal(data.time,v[0]);
    assert.deepEqual(Array.from(data.c),v);
    assert.equal(data.shot.id,cut.id);
    assert.equal(data.mode,cut.mode);
    assert.equal(data.presets[data.mode],cut.preset);
    assert.equal(data.watch,!!cut.watch);
    assert.equal(data.focus,cut.focus);
    assert.equal(data.filmGain,v[18]);
    const gain=n%2?1:1.3;
    if(n%2===0)data.c[18]=gain;
    api.releaseFilmCamera(data);
    assert.equal(data.shot,null);
    assert.equal(data.c[18],gain);
}
console.log(frames,'camera links, frame times, subjects, exposure and reset checked');
const scratch=process.argv[2],dir=scratch?path.resolve(scratch):root;
const assets=path.join(dir,scratch?'thumbs':'assets/site/shots');
const {proof,frames:records}=JSON.parse(read(path.join(assets,'shots.json')));
assert.equal(proof,!!scratch,'Proof metadata supplied to a release check');
const folder=path.join(dir,'Stills');
const offline=read(path.join(folder,'index.html')),web=[],local=[];
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
let total=0;
for(const [i,[n,name]] of picks.entries()){
    const row=records[i],data=fs.readFileSync(path.join(assets,n+'.webp'));
    const image=fs.readFileSync(path.join(folder,name+'.png'));
    assert.equal(image.readUInt32BE(16),3840);
    assert.equal(image.readUInt32BE(20),2160);
    assert.equal(row.source,hash(image));
    assert.equal(row.n,n);
    assert.equal(row.hash,hash(data));
    assert(Math.abs(row.met-view(n)[0])<1e-5);
    total+=data.length;
    const src='art/shot-'+n+'-'+row.hash.slice(0,16)+'.webp';
    const tag=present(i,row,src,false);
    const met=stamp(n),[h,m,s]=met.slice(2).split(':').map(Number);
    assert(Math.abs((h*3600+m*60+s)*(met[1]==='+'?1:-1)-row.met)<.0051);
    assert(tag.includes(met));
    assert(tag.includes('&amp;shot='+n+'"'));
    assert(tag.includes('href="flight.html?frame='+n+'&amp;via=shots"'));
    assert.equal(Math.floor(Number(tag.match(/\?film=([\d.]+)/)[1])*fps),n);
    web.push(tag);
    const plate=present(i,row,'data:image/webp;base64,'+data.toString('base64'),true);
    assert(plate.includes(name+'.png'));
    for(const prefix of ['index','Apollo-11-Cinema'])assert(plate.includes('../'+prefix+'.html?frame='+n+'&amp;via=shots'));
    local.push(plate);
}
assert(offline===template(local,true),'Stale local camera index');
for(const page of [offline,template(web,false)]){
    assert.equal((page.match(/<figure /g)||[]).length,picks.length);
    assert(!page.includes('<script')&&!/https?:\/\//.test(page));
    for(const [heading] of sections)assert(page.includes('href="#'+heading.toLowerCase()+'"'));
}
console.log(picks.length,'verified 4K stills, offline and web links,',total,'bytes in previews',proof?'(test exposures)':'');
