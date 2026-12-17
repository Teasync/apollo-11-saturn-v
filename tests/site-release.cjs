// Audit the exact published files, including resources not used on this device.
'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const args=process.argv.slice(2);
const root=path.resolve(args.find(a=>!a.startsWith('--'))||'sites/apollo-11/dist');
const preview=args.includes('--preview');
const names=new Set(),used=new Set();
let bytes=0;
function inventory(folder=''){
    for(const entry of fs.readdirSync(path.join(root,folder),{withFileTypes:true})){
        const key=folder+entry.name;
        assert(!entry.name.startsWith('.')&&!entry.isSymbolicLink(),key);
        if(entry.isDirectory())inventory(key+'/');
        else {
            const size=fs.statSync(path.join(root,key)).size;
            assert(size>0,key+' is empty');
            names.add(key);
            bytes+=size;
        }
    }
}
function reference(url){
    const key=url.split(/[?#]/)[0].replace(/^\.\//,'')||'index.html';
    assert(names.has(key),'Missing asset '+url);
    used.add(key);
    return path.join(root,key);
}
const read=name=>fs.readFileSync(reference(name),'utf8');
function checkBinary(spec,prefix=''){
    const key=prefix+spec.url,b=fs.readFileSync(reference(key));
    assert.equal(b.length,spec.bytes,'Wrong size for '+key);
    assert.equal(crypto.createHash('sha256').update(b).digest('hex'),spec.hash,'Changed '+key);
    return b;
}
function literal(file,key){
    const line=read(file).split('\n').find(l=>l.startsWith('const '+key+'='));
    assert(line,'Missing '+key+' in '+file);
    return JSON.parse(line.slice(line.indexOf('=')+1).replace(/;$/,''));
}

inventory();
const pages=['index.html','flight.html','notes.html'];
if(!preview)pages.push('shots.html');
for(const doc of pages){
    const page=read(doc);
    for(const [,tag,url] of page.matchAll(/\b(href|src|poster)="([^"]+)"/g)){
        if(tag==='href'&&url.startsWith('https://'))continue;
        if(url.startsWith('#')){
            assert(page.includes('id="'+url.slice(1)+'"'),url);
            continue;
        }
        const target=reference(url);
        if(/\.(css|js)$/.test(target)){
            const rev=crypto.createHash('sha256').update(fs.readFileSync(target)).digest('hex').slice(0,16);
            assert(url.endsWith('?v='+rev),'Missing or stale script or style version in '+url);
        }
    }
    for(const [,set] of page.matchAll(/\bsrcset="([^"]+)"/g)){
        for(const item of set.split(','))reference(item.trim().split(/\s+/)[0]);
    }
}
for(const key of [...used].filter(name=>name.endsWith('.css'))){
    for(const [,url] of read(key).matchAll(/url\(["']?([^'")]+)["']?\)/g)){
        if(!url.startsWith('data:'))reference(url);
    }
}
const screen=JSON.parse(read('app.webmanifest'));
reference(screen.start_url);
for(const {src} of screen.icons)reference(src);
for(const {url} of screen.shortcuts)reference(url);
const frames=[...read('notes.html').matchAll(/href="flight\.html\?frame=(\d+)&amp;via=notes"/g)].map(m=>Number(m[1]));
assert.equal(new Set(frames).size,6);
for(const n of frames){
    assert(n>=0&&n<2880);
    for(const w of [720,1440])assert(used.has('art/frame-'+n+'-'+w+'.webp'));
}
const helper=read('player.js').match(/const smokeWorkerURL='(steam-([a-f0-9]{16})\.js)'/);
if(helper){
    const src=fs.readFileSync(reference(helper[1]));
    assert.equal(crypto.createHash('sha256').update(src).digest('hex').slice(0,16),helper[2]);
}
const files=literal('player.js','files');
for(const key of ['shared','touch','desktop']){
    for(const spec of Object.values(files[key])){
        assert(spec.url.endsWith('-'+spec.hash.slice(0,16)+'.bin'),spec.url);
        checkBinary(spec);
    }
}
assert.deepEqual(Object.keys(files.touch).sort(),Object.keys(files.desktop).sort());
const movie=literal('film.js','stream');
const {base,chapters,segments,init,duration,fps}=movie;
assert.equal(fps,24);
assert.equal(duration*fps,movie.frames);
if(!preview){
    const {picks,stamp}=require('../tools/site/shots.cjs');
    const shots=read('shots.html');
    assert(read('index.html').includes('href="shots.html"'));
    assert(read('notes.html').includes('href="shots.html"'));
    const links=[...shots.matchAll(/href="flight\.html\?frame=(\d+)&amp;via=shots"/g)];
    assert.equal(links.length,picks.length);
    const times=[...shots.matchAll(/href="\.\/\?film=([\d.]+)&amp;shot=(\d+)"/g)];
    assert.equal(times.length,picks.length);
    for(const [i,[n]] of picks.entries()){
        const file=[...used].find(name=>name.startsWith('art/shot-'+n+'-'));
        assert(file,'Missing image for camera '+i);
        const digest=crypto.createHash('sha256').update(fs.readFileSync(reference(file))).digest('hex').slice(0,16);
        assert.equal(file,'art/shot-'+n+'-'+digest+'.webp');
        assert.equal(Number(links[i][1]),n);
        assert.equal(Math.floor(Number(times[i][1])*fps),n);
        assert.equal(Number(times[i][2]),n);
        assert(shots.includes('id="view-'+n+'"')&&shots.includes(stamp(n)));
    }
    console.log('Matched the camera index, film timestamps and 3D links to all',picks.length,'cuts');
    assert.equal(movie.frames,2880);
    assert.equal(chapters.length,13);
    assert.match(read('index.html'),/Watch film\s+<span class="duration">2:00<\/span>/);
}else assert.match(read('index.html'),/Preview\s+<span class="duration">/);
assert.equal(chapters[0].time,0);
let prior=-1;
for(const item of chapters){
    assert(item.title&&item.time>prior&&item.time<duration);
    reference(base+item.still);
    prior=item.time;
}
for(const text of ['guide','captions']){
    const data=read(base+text+'.vtt');
    assert.match(data,/^WEBVTT\n/);
    assert(data.includes(' --> '));
}
if(movie.soundtrack){
    assert(read('index.html').includes('id="filmMix"'));
    const sound=movie.microphones;
    const names=sound.map(file=>file.url);
    for(const spec of sound)checkBinary(spec,base);
    const list=read(base+'mic.m3u8');
    assert(list.includes('#EXT-X-MAP:URI="mic.mp4"'));
    assert(list.trim().endsWith('#EXT-X-ENDLIST'));
    const clips=[...list.matchAll(/#EXTINF:([\d.]+),\n([^\n]+)/g)];
    const seconds=clips.reduce((total,item)=>total+Number(item[1]),0);
    assert.ok(Math.abs(seconds-duration)<.024);
    assert.deepEqual(names,['mic.m3u8','mic.mp4',...clips.map(item=>item[2])]);
}
function verifyEdition({playlist='flight.m3u8',init,segments,bytes,soundtrack}){
    const list=read(base+playlist);
    assert(list.includes('#EXT-X-MAP:URI="'+init.url+'"'));
    assert(list.trim().endsWith('#EXT-X-ENDLIST'));
    let patch,offset=0;
    assert.equal(!!soundtrack,!!movie.soundtrack);
    if(soundtrack){
        const hls=checkBinary(soundtrack.hls,base).toString();
        assert(hls.includes('CLOSED-CAPTIONS=NONE'));
        assert(hls.includes('NAME="Exterior only"')&&hls.includes('URI="mic.m3u8"'));
        assert(hls.endsWith('AUDIO="mic"\n'+playlist+'\n'));
        patch=checkBinary(soundtrack.data,base);
    }
    function validate(spec){
        const original=checkBinary(spec,base);
        if(!patch)return;
        const [start,end,header,a,b,expected]=spec.exterior;
        assert(start===offset&&start<end&&end<=patch.length&&header>0&&header<=end-start);
        assert(a>=0&&b>=a&&b<=original.length);
        const hash=crypto.createHash('sha256').update(patch.subarray(start,start+header))
            .update(original.subarray(a,b)).update(patch.subarray(start+header,end)).digest('hex');
        assert.equal(hash,expected,'Different exterior fragment '+spec.url);
        offset=end;
    }
    validate(init);
    const marks=[...list.matchAll(/#EXTINF:([\d.]+),\n([^\n]+)/g)];
    assert.equal(marks.length,segments.length);
    let end=0,size=init.bytes;
    for(const [n,part] of segments.entries()){
        assert.equal(part.url,marks[n][2]);
        assert.equal(part.start,end);
        assert(part.stop>part.start);
        assert(Math.abs(part.stop-part.start-Number(marks[n][1]))<1e-5);
        validate(part);
        end=part.stop;size+=part.bytes;
    }
    assert.equal(end,duration);
    if(patch)assert.equal(offset,patch.length);
    if(bytes!=null)assert.equal(size,bytes);
    console.log(playlist,segments.length,'verified segments,',size,'bytes');
    return size;
}
verifyEdition(movie);
assert(!('saver' in movie));
assert(!read('index.html').includes('id="filmQuality'));
assert(![...names].some(f=>/saver\.m3u8|part-save-|start-save|save-ambient/.test(f)));
const stale=[...names].filter(file=>!used.has(file)&&!file.endsWith('-OFL.txt'));
assert.deepEqual(stale,[],'Unreferenced files in the build: '+stale.join(', '));
console.log(names.size,'assets,',bytes,'bytes,',frames.length,'views,',movie.frames,'frames,',chapters.length,'chapters');
