// Flight notes remain useful without WebGL. No 3D resources or film
// fragments should be downloaded while looking through the plates.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {root,open,snapshot,sizes}=require('./site.cjs');
const {view}=require('../tools/film/sequence.cjs');
const bin=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
async function check(){
    const browser=await chromium.launch({executablePath:bin,headless:true});
    try{
        const errors=[],page=await open(browser,true,errors);
        const requests=[];
        page.on('request',r=>requests.push(new URL(r.url()).pathname));
        await page.goto(root.href);
        const notes=page.locator('.notesLink');
        for(const [width,height] of sizes){
            await page.setViewportSize({width,height});
            const usable=await notes.evaluate(el=>{
                const {x,y,width:w,height:h}=el.getBoundingClientRect();
                const mark=document.querySelector('.badgeline').getBoundingClientRect();
                return w>=43&&h>=43&&x>=mark.right+8&&el.contains(document.elementFromPoint(x+w/2,y+h/2));
            });
            assert(usable,'Notes link '+width);
            if([390,320,844,1440].includes(width))await snapshot(page,'cover-'+width);
        }
        await notes.tap();
        await page.waitForURL('**/notes.html');
        await page.evaluate(async()=>{
            await document.fonts.ready;
            await Promise.all(Array.from(document.images,async i=>{i.loading='eager';await i.decode()}))
        });
        const entries=await page.locator('article .still').evaluateAll(links=>links.map(el=>[
            el.getAttribute('href'),el.querySelector('.stamp').textContent,el.querySelector('img').naturalWidth]));
        assert.equal(entries.length,6);
        let last=-1;
        for(const [href,stamp,width] of entries){
            assert.match(href,/^flight\.html\?frame=\d+&via=notes$/);
            const frame=Number(new URL(href,root).searchParams.get('frame'));
            assert(frame>last&&frame<2880&&width>500);
            const [hour,min,sec]=stamp.slice(2).split(':').map(Number);
            assert(Math.abs(hour*3600+min*60+sec-view(frame)[0])<.0051);
            last=frame;
        }
        console.log('Six photographed views, mission times and camera links');
        for(const [width,height] of sizes){
            await page.setViewportSize({width,height});
            await page.evaluate(async()=>{
                scrollTo(0,0);
                for(let i=0;i<2;i++)await new Promise(requestAnimationFrame);
                if(document.body.getBoundingClientRect().height<document.body.scrollHeight-1)
                    throw Error('Sticky navigation ends before notes');
            });
            const overflowing=await page.evaluate(()=>Array.from(document.querySelectorAll('header,nav a,article,article p,details,summary,h1,h2,footer,a.still'))
                .filter(e=>e.getBoundingClientRect().right>innerWidth+.1||e.scrollWidth>e.clientWidth+2).map(e=>e.tagName));
            assert(!overflowing.length,width+' '+overflowing.join(','));
            if([390,320,844,1440].includes(width))await snapshot(page,'notes-'+width);
        }
        await page.setViewportSize({width:390,height:844});
        await page.locator('nav a.source').tap();
        for(const el of await page.locator('summary').all()){
            await el.tap();
            assert(await el.evaluate(n=>n.parentElement.open));
            assert(await page.evaluate(()=>document.documentElement.scrollWidth===innerWidth&&
                Math.abs(document.querySelector('nav').getBoundingClientRect().top)<1));
        }
        await page.locator('nav .back').tap();
        await page.waitForURL(root.href);
        assert(!requests.some(u=>/\/(flight|movie|film)\//.test(u)));
        assert(!errors.length,errors.join('\n'));
        console.log('Notes and sources at',sizes.length,'screen sizes, no playback payload');
        if(process.argv.includes('--return')){
            await page.setViewportSize({width:390,height:844});
            await notes.tap();
            await page.waitForURL('**/notes.html');
            await page.locator('article .still').last().tap();
            await page.waitForURL('**/flight.html?frame=*&via=notes');
            const back=page.getByRole('link',{name:'Return to flight notes'});
            await back.waitFor({timeout:80000});
            await snapshot(page,'notes-return');
            await back.tap();
            await page.waitForURL('**/notes.html*');
            const visible=await page.locator('article .still').last().evaluate(e=>{
                const r=e.getBoundingClientRect();
                return r.top<=innerHeight&&r.bottom>0;
            });
            assert(visible,'Lost place in notes');
            assert(!errors.length,errors.join('\\n'));
            console.log('Returned to the original entry');
        }
    }finally{await browser.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1});

