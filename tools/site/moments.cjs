// Derive the companion's plates from the film itself. The label, the
// photograph and the interactive view are all indexed by the same frame.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const assert=require('node:assert/strict');
const {view}=require('../film/sequence.cjs');
const sharp=require('sharp');
const art=path.resolve(__dirname,'../../assets/site/stills');
const template=fs.readFileSync(path.join(__dirname,'notes.html'),'utf8');
const scenes=[...template.matchAll(/<!--FRAME (\d+)-->/g)].map(m=>Number(m[1]));
const sizes=[720,1440];
const plate=(n,w)=>'frame-'+n+'-'+w+'.webp';
async function develop(dir,source){
    const rows=new Map();
    for(const line of fs.readFileSync(path.join(dir,'frames.ndjson'),'utf8').trim().split('\n')){
        const row=JSON.parse(line);
        rows.set(row.n,row);
    }
    fs.mkdirSync(source,{recursive:true});
    for(const n of scenes){
        const file=path.join(dir,String(n).padStart(5,'0')+'.png');
        const row=rows.get(n);
        const image=fs.readFileSync(file);
        if(!process.argv.includes('--proof')){
            assert.equal(row.n,n);
            assert(Math.abs(row.met-view(n)[0])<.00001,'Wrong film clock for '+n);
            assert.equal(crypto.createHash('sha256').update(image).digest('hex'),row.hash);
        }
        for(const w of sizes)await sharp(image).resize(w).webp({quality:93,effort:6,smartSubsample:true})
            .toFile(path.join(source,plate(n,w)));
        console.log('Prepared exposure',n,stamp(n));
    }
}
function stamp(n){
    const t=view(n)[0],k=Math.round(Math.abs(t)*100),two=num=>('0'+num).slice(-2);
    return 'T'+(t<0?'−':'+')+two(Math.floor(k/360000))+':'+two(Math.floor(k/6000)%60)+':'+
        two(Math.floor(k/100)%60)+'.'+two(k%100);
}
function packageNotes(dest){
    let page=template;
    for(const n of scenes){
        for(const w of sizes){
            const name=plate(n,w);
            fs.copyFileSync(path.join(art,name),path.join(dest,'art',name));
        }
        const [small,large]=sizes.map(w=>plate(n,w));
        const heading=page.split('<!--FRAME '+n+'-->')[1].match(/<h2>([^<]+)<\/h2>/)[1];
        const body='<a class="still" id="view-'+n+'" aria-label="Open '+heading+' in 3D at '+stamp(n)+'" href="flight.html?frame='+n+'&amp;via=notes">'+
            '<img src="art/'+small+'" srcset="art/'+small+' 720w, art/'+large+' 1440w" '+
            'sizes="(max-width: 800px) 92vw, (max-width: 1340px) 52vw, 675px" width="1440" height="810" '+
            (n===scenes[0]?'fetchpriority="high"':'loading="lazy"')+' alt="">'+
            '<span class="stamp">'+stamp(n)+'</span>'+
            '<span class="explore">Open in 3D <svg aria-hidden="true" viewBox="0 0 20 20" width="17" height="17" '+
            'stroke="currentColor" fill="none" stroke-width="1.6"><path d="M4 16 16 4m-10 0h10v10"/></svg></span></a>';
        page=page.replace('<!--FRAME '+n+'-->',body);
    }
    fs.writeFileSync(path.join(dest,'notes.html'),page);
    fs.copyFileSync(path.join(__dirname,'notes.css'),path.join(dest,'notes.css'));
}
const [op,input]=process.argv.slice(2);
if(op==='render')develop(input,art).catch(e=>{console.error(e);process.exitCode=1});
else if(op==='pack')packageNotes(input);
else throw Error('Pass render <film directory> or pack <site directory>');

