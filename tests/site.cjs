// Serve sites/apollo-11/dist on localhost first. This suite accepts only
// loopback URLs, with separate touch and mouse contexts.
const {chromium}=require('playwright');
const path=require('node:path'),fs=require('node:fs'),os=require('node:os');
const assert=require('node:assert/strict');
const root=new URL(process.env.SITE_URL||'http://127.0.0.1:8639/');
assert(['127.0.0.1','localhost'].includes(root.hostname));
const out=process.env.SHOTS||os.tmpdir();
const mac=process.platform==='darwin';
const fallback=mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined;
const sizes=[[390,844],[430,932],[375,667],[320,568],[768,1024],[844,390],[667,375],[568,320],[1024,768],[1440,900],[1920,800]];
async function snapshot(page,key){
    await page.screenshot({path:path.join(out,key+'.png'),scale:'css',timeout:30000});
}
async function layout(page){
    return page.evaluate(()=>{
        const width=innerWidth,height=innerHeight;
        const viewport={width,height};
        const misses=[],overlaps=[];
        const shown=n=>{
            if(!n||n.hidden||!n.offsetWidth||!n.offsetHeight||n.closest('[hidden]'))return false;
            for(let el=n;el;el=el.parentElement){
                const s=getComputedStyle(el);
                if(s.visibility==='hidden'||s.opacity==='0'||s.display==='none'||el.inert)return false;
            }
            return true;
        };
        const elements=[...document.querySelectorAll('a,button,#rail,.titleBlock h1,nav button,.dateline,#phase,#place,#flight')].filter(shown);
        const unique=elements.filter(n=>!elements.some(p=>p!==n&&p.contains(n)));
        const identify=n=>n.id||n.innerText.slice(0,20)||n.title;
        for(const n of unique){
            const o=n.getBoundingClientRect();
            if(o.left<-1||o.right>width+1||o.bottom>height+1||o.top<-1)misses.push(identify(n));
            for(const b of unique){
                if(n===b)break;
                const q=b.getBoundingClientRect();
                if(Math.min(o.right,q.right)>Math.max(o.left,q.left)+1&&
                    Math.min(o.bottom,q.bottom)>Math.max(o.top,q.top)+1)overlaps.push([identify(n),identify(b)]);
            }
        }
        return {viewport,misses,overlaps};
    });
}
async function open(browser,touch,errors){
    const page=await browser.newPage({viewport:touch?{width:390,height:844}:{width:1440,height:900},
        hasTouch:touch,isMobile:touch,deviceScaleFactor:touch?3:1});
    page.on('console',m=>{
        const msg=m.text();
        if(m.type()==='error'||msg.includes('INVALID_'))errors.push(msg.slice(0,380));
        if(m.type()==='error')console.log('Error',msg.slice(0,244),m.location());
    });
    page.on('pageerror',e=>{errors.push(e.message);console.log('Error',e.stack.slice(0,410))});
    return page;
}
async function launch(page){
    await page.goto(new URL('flight.html?test',root).href,{waitUntil:'domcontentloaded'});
    const begin=Date.now();
    await page.waitForFunction(()=>!!window.preview||!document.getElementById('problem')?.hidden,null,{timeout:85000});
    if(!await page.evaluate(()=>!!window.preview))throw Error(await page.locator('#reason').innerText());
    const result=await page.evaluate(()=>{
        const {device:d,player:p}=preview;
        const list=performance.getEntriesByType('resource').filter(e=>e.name.includes('/flight/'));
        const bytes=list.reduce((a,v)=>a+v.decodedBodySize,0);
        d.render();
        const g=d.g,pixels=new Uint8Array(d.w*d.h*4);
        g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,pixels);
        let l=0;
        for(let i=0;i<pixels.length;i+=4)l+=pixels[i];
        const downloads=list.map(e=>new URL(e.name).pathname.split('/').pop().replace(/-[a-f0-9]{16}\.bin$/,''));
        return {mobile:d.mobile,downloads,bytes,hdr:d.hdr,w:d.w,h:d.h,
            drawCalls:d.count,error:g.getError(),mean:Math.round(l*4/pixels.length),
            quality:p.quality,time:p.time};
    });
    console.log('Online in',Date.now()-begin,'ms',result);
    assert.equal(result.error,0);assert(result.mean>=8);
    const {downloads}=result;
    assert.equal(new Set(downloads).size,downloads.length,'Duplicate startup request');
    assert.deepEqual(downloads.filter(k=>/^(sky|wind)/.test(k)).sort(),['sky14','wind14']);
    assert.equal(downloads.filter(k=>k.startsWith('cryogenic-')).length,1);
    assert(!downloads.some(k=>/^(lightoff-|deluge-|expansion|mixing|chambers|outerLayer)/.test(k)));
    if(result.mobile)assert(result.bytes<20e6,'The mobile countdown should not load later effects');
    assert.equal(result.time,-20);
    return result;
}
async function run(){
    const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||fallback,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    const errors=[];
    try{
        const page=await open(browser,true,errors);
        const jobs=process.argv.slice(2);
        if(jobs.includes('home')){
            for(const [width,height] of sizes){
                await page.setViewportSize({width,height});
                await page.goto(root.href);
                await page.evaluate(()=>Promise.all([document.fonts.ready,document.querySelector('.plate img').decode()]));
                const stats=await layout(page);
                console.log('Cover',width,height,stats.misses,stats.overlaps);
                await snapshot(page,'cover-'+width);
            }
            await page.setViewportSize({width:390,height:844});
        }
        if(jobs.includes('live')){
            const info=await launch(page);
            assert(info.mobile);
            for(const [width,height] of sizes.slice(0,9)){
                await page.setViewportSize({width,height});
                await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
                const stats=await layout(page);
                console.log('Player',width,height,stats.misses,stats.overlaps);
                await snapshot(page,'handset-'+width);
            }
        }
        if(jobs.includes('desktop')){
            await page.close();
            const other=await open(browser,false,errors);
            const info=await launch(other);
            assert(!info.mobile);
            await snapshot(other,'desk');
        }
        if(errors.length)throw Error(errors.slice(0,3).join('\n'));
    }finally{await browser.close()}
}
if(require.main===module)run().catch(err=>{console.error(err);process.exitCode=1});
module.exports={root,open,launch,layout,snapshot,sizes};
