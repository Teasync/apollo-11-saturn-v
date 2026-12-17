// Real navigations from the camera index into the editor's time and
// viewpoint. Exercises the file:// build as well as the touch layout.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const path=require('node:path'),assert=require('node:assert/strict');
const {root,open,snapshot,sizes}=require('./site.cjs');
const {view,at}=require('../tools/film/sequence.cjs');
const {picks,stamp}=require('../tools/site/shots.cjs');
const bin=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
const album=pathToFileURL(path.resolve(__dirname,'../Stills/index.html')).href;

async function layout(page,local){
    await page.evaluate(async()=>{
        await document.fonts.ready;
        await Promise.all(Array.from(document.images,img=>{img.loading='eager';return img.decode()}));
    });
    const listing=await page.locator('figure').evaluateAll(items=>items.map(e=>[
        e.id,e.querySelector('img').naturalWidth,e.querySelector('figcaption span').textContent]));
    assert.equal(listing.length,picks.length);
    for(const [i,[n]] of picks.entries()){
        const [id,w,t]=listing[i];
        assert.equal(id,'view-'+n);
        assert(w>=800);
        assert.equal(t,stamp(n));
    }
    for(const [width,height] of [...sizes,[640,360],[380,756],[652,400]]){
        await page.setViewportSize({width,height});
        const errors=await page.evaluate(async()=>{
            scrollTo(0,0);
            await new Promise(requestAnimationFrame);
            const issues=[];
            if(document.documentElement.scrollWidth>innerWidth)issues.push('page');
            for(const el of document.querySelectorAll('nav a,figure,h1,h3,figcaption a,header a,footer a')){
                const rect=el.getBoundingClientRect();
                if(rect.right>innerWidth+.5||rect.left<-.5||el.scrollWidth>el.clientWidth+1)
                    issues.push(el.tagName+' '+el.innerText.slice(0,60));
                if(el.tagName==='A'&&(rect.width<43||rect.height<43))issues.push('small '+el.innerText);
            }
            return issues;
        });
        assert(!errors.length,width+' '+errors.join(', '));
        if([320,390,844,1440].includes(width))await snapshot(page,(local?'plates-':'shots-')+width);
    }
    await page.setViewportSize({width:390,height:844});
    for(const id of ['ascent','orbit','docking','launch']){
        await page.locator('nav [href="#'+id+'"]').tap();
        await page.waitForFunction(id=>{
            const top=document.getElementById(id).getBoundingClientRect().top;
            return top>=document.querySelector('nav').getBoundingClientRect().bottom-1&&top<=innerHeight*.4;
        },id,{timeout:8000});
        if(id==='docking')await snapshot(page,(local?'plates-':'shots-')+'docking');
    }
    console.log(local?'Offline':'Phone',listing.length,'stills, controls and mission anchors across',sizes.length+3,'sizes');
}
async function visit(page,n,selector){
    const el=page.locator('#view-'+n+' '+selector);
    await el.evaluate(e=>{
        e.scrollIntoView({block:'center'});
        e.href+='&test';
    });
    await el.tap();
    await page.waitForURL('**/*html?frame='+n+'&via=shots&test');
    await page.waitForFunction(()=>window.preview?.player?.shot,null,{timeout:85000});
    const state=await page.evaluate(()=>{
        const p=preview.player;
        return {time:p.time,id:p.shot.id,mode:p.mode,focus:p.focus,pose:Array.from(p.c.slice(7,13))};
    });
    assert.deepEqual(state,{time:view(n)[0],id:at(n).id,mode:at(n).mode,focus:at(n).focus,pose:view(n).slice(7,13)});
    const back=page.getByRole('link',{name:'Return to camera index'});
    await snapshot(page,'shots-camera-'+n);
    await back.tap();
    await page.waitForFunction(()=>document.querySelector('figure')!==null);
    await page.waitForFunction(n=>{
        const r=document.getElementById('view-'+n).getBoundingClientRect();
        return r.top<innerHeight&&r.bottom>document.querySelector('nav').getBoundingClientRect().bottom;
    },n,{timeout:15000});
    console.log('Returned from 3D at',stamp(n));
}
async function test(){
    const browser=await chromium.launch({headless:true,executablePath:bin});
    try{
        const errors=[],requests=[];
        const page=await open(browser,true,errors);
        page.on('request',r=>requests.push(new URL(r.url()).pathname));
        await page.goto(root.href);
        for(const [width,height] of [...sizes,[651,375]]){
            await page.setViewportSize({width,height});
            assert(await page.locator('.shotLink').evaluate(a=>{
                const {x,y,width:w,height:h}=a.getBoundingClientRect();
                const right=document.querySelector('.badgeline').getBoundingClientRect().right;
                return x-right>=0&&w>=43&&h>=43&&a.contains(document.elementFromPoint(x+w/2,y+h/2));
            }),'Index link blocked at '+width);
        }
        await page.setViewportSize({width:390,height:844});
        await page.locator('.shotLink').tap();
        await page.waitForURL('**/shots.html');
        await layout(page,false);
        await page.locator('header [href="notes.html"]').tap();
        await page.locator('.intro [href="shots.html"]').tap();
        await page.waitForURL('**/shots.html');
        assert(!requests.some(u=>/\/(flight\/|movie-|player\.js|steam-)/.test(u)),'Unexpected player resources');
        await visit(page,2016,'.shot');
        const clip=page.locator('#view-1290 figcaption a');
        await clip.evaluate(e=>e.scrollIntoView({block:'center'}));
        await clip.tap();
        await page.waitForFunction(()=>{
            const v=document.querySelector('#movie');
            return v?.readyState>=2&&Math.abs(v.currentTime-1290.5/24)<.044&&
                new URL(document.querySelector('#phone3D').href).searchParams.get('frame')==='1290';
        },null,{timeout:55000});
        await snapshot(page,'shots-film');
        await page.locator('#closeFilm').tap();
        await page.waitForURL('**/shots.html*');
        await page.waitForFunction(()=>{
            const rect=document.querySelector('#view-1290').getBoundingClientRect();
            return rect.top<innerHeight&&rect.bottom>document.querySelector('nav').getBoundingClientRect().bottom;
        });
        await page.close();
        assert(!errors.length,errors.join('\n'));
        const local=await open(browser,true,errors);
        const traffic=[];
        local.on('request',r=>{if(/^https?:/.test(r.url()))traffic.push(r.url())});
        await local.goto(album);
        await layout(local,true);
        await local.setViewportSize({width:996,height:612});
        await visit(local,779,'figcaption a:first-of-type');
        await visit(local,picks[34][0],'figcaption a:last-of-type');
        assert.deepEqual(traffic,[]);
        assert(!errors.length,errors.join('\n'));
        console.log('Film, mobile and both offline players returned to the correct exposures');
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
