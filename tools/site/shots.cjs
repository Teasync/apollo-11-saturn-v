// One exposure from each camera setup in the final cut. The original
// PNG, view in 3D and position in the film always share the same frame.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const assert=require('node:assert/strict');
const {edit,fps,view}=require('../film/sequence.cjs');
const root=path.resolve(__dirname,'../..');
const assets=path.join(root,'assets/site/shots'),album=path.join(root,'Stills');
const picks=[
    [48,'Pad-39A','Pad 39A'],[132,'Vapor','Cryogenic vapor'],[201,'Release','Nose cover release'],
    [255,'Count','Final count'],[346,'Ignition','F-1 ignition'],[417,'Liftoff','Liftoff'],
    [491,'First-Motion','First motion'],[529,'Lagoon','Across the lagoon'],[585,'Ice-in-the-Fire','Ice in the fire'],
    [676,'Above-39A','Above Pad 39A'],[714,'Press-Site','From the press site'],[779,'Atlantic','Out over the Atlantic'],
    [864,'Roll','Pitch and roll'],[952,'Causeway-Tracking','From the causeway'],[960,'Transonic','The sound barrier'],
    [1056,'Max-Q','Maximum dynamic pressure'],[1116,'Plume','Plume expansion'],[1188,'Four-Engines','Four engines burning'],
    [1290,'Staging','First stage separation'],[1358,'Spent-S-IC','The spent S-IC'],[1464,'Interstage','Interstage jettison'],
    [1533,'Escape-Tower','Escape tower jettison'],[1599,'Second-Stage','Second stage ascent'],[1698,'Second-Separation','Second stage separation'],
    [1794,'Ullage','Ullage motors fall away'],[1860,'Cutoff','Engine cutoff'],[1932,'Orbit','Parking orbit'],
    [2016,'Sunrise','Orbital sunrise'],[2112,'Restart','Third stage restart'],[2172,'Injection-Burn','Translunar injection'],
    [2295,'Panels','Adapter panels open'],[2362,'Turnaround','Columbia turns around'],[2466,'Eagle','Eagle in the adapter'],
    [2532,'Approach','Final approach'],[2596,'Docking','Docking'],[2712,'Extraction','Extracting Eagle'],
    [2820,'Columbia-and-Eagle','Columbia and Eagle']
];
const sections=[['Launch',0],['Ascent',12],['Orbit',24],['Docking',30]];
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const two=n=>String(n).padStart(2,'0');
const file=n=>String(n).padStart(5,'0')+'.png';
const still=i=>i===picks.length-1?1600:864;
const html=s=>s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;');
function stamp(n){
    const met=view(n)[0],k=Math.round(Math.abs(met)*100);
    return 'T'+(met<0?'−':'+')+two(Math.floor(k/360000))+':'+two(Math.floor(k/6000)%60)+':'+
        two(Math.floor(k/100)%60)+'.'+two(k%100);
}
assert.equal(picks.length,edit.length);
assert.equal(new Set(picks.map(entry=>entry[1])).size,picks.length);
for(const [i,[n,name]] of picks.entries()){
    assert(n>=edit[i].start&&n<edit[i].end,'Frame outside cut '+i);
    assert(/^[a-zA-Z0-9-]+$/.test(name));
}
const glyph=(d,size=19)=>'<svg aria-hidden="true" width="'+size+'" height="'+size+
    '" viewBox="0 0 24 24" stroke-width="1.65" stroke="currentColor" stroke-linejoin="round" fill="none"><path d="'+d+'"/></svg>';
const home=glyph('M3 11 12 3l9 8v10h-7v-7h-4v7H3Z',22);
const cube=glyph('M12 2 21 7v10l-9 5-9-5V7L12 2ZM12 22V12M3 7l9 5 9-5M7.6 4.5l9 5');
const expand=glyph('M4 10V4h6m4 0h6v6M4 14v6h6m4 0h6v-6');
const play=glyph('M7 4v16l13-8Z',16);

function present(i,record,src,local){
    const [n,name,title]=picks[i],t=stamp(n);
    const label=html(title),w=record.width;
    function live(entry){return entry+'?frame='+n+'&amp;via=shots'}
    const main=local?name+'.png':live('flight.html');
    const description=local?'Open 4K still of '+label:'Open '+label+' in 3D at '+t;
    const actions=local?
        '<a href="'+live('../index.html')+'" aria-label="Open '+label+' in 3D offline">3D</a>'+
        '<a href="'+live('../Apollo-11-Cinema.html')+'" aria-label="Open '+label+' in Cinema offline">Cinema</a>':
        '<a href="./?film='+((n+.5)/fps).toFixed(6)+'&amp;shot='+n+'" aria-label="Watch '+label+' in the film">'+play+
        'Film '+Math.floor(n/(fps*60))+':'+two(Math.floor(n/fps)%60)+'</a>';
    return '<figure id="view-'+n+'">\n'+
        '<a class="shot" href="'+main+'" aria-label="'+description+'">'+
        '<img src="'+src+'" width="'+w+'" height="'+(w*9/16)+'" decoding="async" '+
        (i===0?'fetchpriority="high"':(i>2?'loading="lazy"':''))+' alt="">'+
        '<h3><span>'+two(i+1)+'</span>'+label+(local?expand:cube)+'</h3></a>\n'+
        '<figcaption><span>'+t+'</span>'+actions+'</figcaption>\n</figure>\n';
}
function template(figures,local){
    let head='<link rel="icon" href="mark.svg" type="image/svg+xml">\n<link rel="stylesheet" href="flight-deck.css">\n<link rel="stylesheet" href="shots.css">';
    if(local){
        const fonts=fs.readFileSync(path.join(root,'web/player.css'),'utf8').split(':root{')[0]
            .replace(/@([\w-]+\.woff2)@/g,(_,font)=>'data:font/woff2;base64,'+fs.readFileSync(path.join(root,'assets',font),'base64'));
        head='<style>'+fonts+fs.readFileSync(path.join(__dirname,'shots.css'),'utf8')+'</style>';
    }
    const links=sections.map(([heading])=>'<a href="#'+heading.toLowerCase()+'">'+heading+'</a>');
    const photos=sections.map(([heading,start],s)=>{
        const id=heading.toLowerCase(),end=sections[s+1]?.[1]??figures.length;
        return '<section id="'+id+'" aria-labelledby="title-'+id+'"><h2 id="title-'+id+'">'+heading+
            '<span>'+two(start+1)+'–'+two(end)+'</span></h2>\n<div class="plates">\n'+
            figures.slice(start,end).join('')+'</div></section>';
    });
    const copy=local?
        'Select a frame to open its 4K still. Choose 3D or Cinema below it to take control of the camera in either offline player.':
        'Pick a frame to explore it in 3D. Tap the play button below it to watch the same moment in the film.';
    return ['<!doctype html>','<html lang="en">','<head>','<meta charset="utf-8">',
        '<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">',
        '<meta name="theme-color" content="#07121f">',
        '<meta name="description" content="Revisit all 37 views from the Apollo 11 film. Open any camera in the simulation.">',
        '<title>Camera index · Apollo 11</title>',head,'</head>','<body id="top">',
        '<header><div><a class="brand" href="'+(local?'../index.html':'./')+'">'+home+'Apollo 11</a>'+
        (local?'<span>37 stills · 4K</span>':'<a href="notes.html">Flight notes</a>')+'</div></header>',
        '<main><div class="title"><h1>Camera index</h1><p>'+copy+'</p></div>',
        '<nav aria-label="Mission phases"><div>'+links.join('')+'</div></nav>',
        photos.join('\n'),
        '<footer><a href="#top">Back to top ↑</a>'+(local?'':'<a href="notes.html#sources">Sources &amp; credits</a>')+'</footer>',
        '</main>','</body>','</html>',''].join('\n');
}
function catalog(dir){
    const rows=new Map();
    for(const line of fs.readFileSync(path.join(dir,'frames.ndjson'),'utf8').split('\n')){
        if(!line)continue;
        const row=JSON.parse(line);
        assert(!rows.has(row.n),'Duplicate frame '+row.n);
        rows.set(row.n,{...row,dir});
    }
    return rows;
}
function publish(file,contents){
    fs.writeFileSync(file+'.partial',contents);
    fs.renameSync(file+'.partial',file);
}
async function render(dir,proof,scratch,firstPass){
    const sharp=require('sharp');
    // Proofs are deliberately isolated. Production packaging accepts only
    // the complete, checksum-matched sequence from a single render.
    if(proof)assert(scratch,'Specify an independent output directory for proofs');
    const art=proof?path.join(scratch,'thumbs'):assets;
    const dest=proof?path.join(scratch,'Stills'):album;
    if(proof){
        assert.notEqual(path.resolve(dest),album);
        assert.notEqual(path.resolve(art),assets);
    }
    const rows=catalog(dir),fallback=proof?catalog(proof):new Map();
    if(!proof)assert.equal(rows.size,edit.at(-1).end,'Render the entire film before preparing the final index');
    // A retake can replace only the originally selected, unedited PNG.
    // Check all prior stills before publishing any part of a revised album.
    const replace=new Map();
    if(firstPass){
        assert(!proof);
        const read=folder=>JSON.parse(fs.readFileSync(path.join(folder,'film.json')));
        const first=read(firstPass),last=read(dir);
        assert.deepEqual(first.edit,edit);
        assert.deepEqual(last.edit,edit);
        const {retakes,...base}=last.recipe;
        assert.deepEqual(first.recipe,base);
        const old=catalog(firstPass);
        for(const [i,[n,name]] of picks.entries()){
            const png=path.join(dest,name+'.png'),item=rows.get(n);
            assert.equal(item.id,i);
            if(!fs.existsSync(png))continue;
            assert(fs.lstatSync(png).isFile());
            const sum=sha(fs.readFileSync(png));
            if(sum===item.hash)continue;
            assert(retakes.cuts.includes(i)&&item.engine===retakes.engine,'Shot outside retakes '+i);
            assert.equal(old.get(n).id,i);
            assert.equal(old.get(n).met,item.met);
            assert.equal(sum,old.get(n).hash,'Edited still at '+png);
            replace.set(png,sum);
        }
    }
    fs.mkdirSync(art,{recursive:true});
    fs.mkdirSync(dest,{recursive:true});
    const manifest=[],figures=[];
    let total=0;
    for(const [i,[n,name]] of picks.entries()){
        const item=rows.get(n)??fallback.get(n);
        assert(item,'No frame '+n);
        // The early camera proof combined two neighboring shots. Its frame
        // numbers and exposure times match, but subsequent cut IDs differ.
        if(rows.has(n))assert.equal(item.id,i);
        assert(Math.abs(item.met-view(n)[0])<.00001,'Wrong time at '+n);
        const src=path.join(item.dir,file(n)),original=fs.readFileSync(src);
        assert.equal(sha(original),item.hash,'Source changed at '+n);
        const png=path.join(dest,name+'.png');
        if(replace.has(png)){
            assert.equal(sha(fs.readFileSync(png)),replace.get(png),'Still changed during render');
            publish(png,original);
        }else if(!fs.existsSync(png)){
            fs.copyFileSync(src,png,fs.constants.COPYFILE_EXCL|fs.constants.COPYFILE_FICLONE);
        }
        assert.equal(sha(fs.readFileSync(png)),item.hash,'Existing still differs at '+png);
        const width=still(i),picture=sharp(original);
        const info=await picture.metadata();
        assert.equal(info.width,3840);
        assert.equal(info.height,2160);
        const data=await picture.resize(width).webp({quality:91,smartSubsample:true,effort:6}).toBuffer();
        const entry={n,width,hash:sha(data),source:item.hash,met:item.met};
        publish(path.join(art,n+'.webp'),data);
        total+=data.length;
        figures.push(present(i,entry,'data:image/webp;base64,'+data.toString('base64'),true));
        manifest.push(entry);
    }
    publish(path.join(art,'shots.json'),JSON.stringify({proof:!!proof,frames:manifest},null,2)+'\n');
    publish(path.join(dest,'index.html'),template(figures,true));
    console.log(figures.length,'shots,',total,'bytes of web images, offline index in',dest);
}
function pack(dest){
    const {proof,frames}=JSON.parse(fs.readFileSync(path.join(assets,'shots.json'),'utf8'));
    assert.equal(proof,false);
    assert.equal(frames.length,picks.length);
    const figures=frames.map((entry,i)=>{
        const n=picks[i][0];
        assert.equal(entry.n,n);
        assert.equal(entry.met,view(n)[0]);
        assert.equal(entry.width,still(i));
        const data=fs.readFileSync(path.join(assets,n+'.webp'));
        assert.equal(entry.hash,sha(data));
        const url='art/shot-'+n+'-'+entry.hash.slice(0,16)+'.webp';
        fs.writeFileSync(path.join(dest,url),data);
        return present(i,entry,url,false);
    });
    fs.copyFileSync(path.join(__dirname,'shots.css'),path.join(dest,'shots.css'));
    fs.writeFileSync(path.join(dest,'shots.html'),template(figures,false));
}
module.exports={picks,sections,stamp,present,template};
if(require.main===module){
    const [op,input,proof,scratch]=process.argv.slice(2);
    if(op==='render'&&proof==='--retakes-from'){
        assert(scratch,'Specify the first render directory');
        render(input,null,null,scratch).catch(e=>{console.error(e);process.exitCode=1});
    }
    else if(op==='render')render(input,proof,scratch).catch(e=>{console.error(e);process.exitCode=1});
    else if(op==='pack')pack(input);
    else throw Error('Use render <frame directory> or pack <site directory>');
}
