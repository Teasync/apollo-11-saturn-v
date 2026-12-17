// Only open the local, standalone player. No local server or remote pages.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
const fs=require('node:fs');
const os=require('node:os');
async function run(f){
    const mac=process.platform==='darwin';
    const fallback=mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':null;
    const browser=await chromium.launch({
        executablePath:process.env.CHROME_PATH||(fallback&&fs.existsSync(fallback)?fallback:undefined),
        // Run Web Audio on Chrome's silent output clock. A headless Mac
        // can report a running context while the hardware clock is frozen.
        headless:true,args:['--disable-audio-output','--enable-webgl',
            mac?'--use-angle=metal':'--enable-unsafe-swiftshader']
    });
    try{
        const [width,height]=String(process.env.SIZE||'1440x900').split('x').map(Number);
        const page=await browser.newPage({viewport:{width,height},deviceScaleFactor:1});
        const out=process.env.SHOTS||path.join(os.tmpdir(),'apollo-study');
        fs.mkdirSync(out,{recursive:true});
        const errors=[];
        page.on('pageerror',e=>{console.error(e.message.slice(0,900));errors.push(e.message)});
        page.on('console',m=>{
            const t=m.text();
            if(m.type()==='error'||t.includes('INVALID_OPERATION'))errors.push(t.slice(0,460));
            if(t.length<1300)console.log(m.type(),t);
        });
        await page.goto(pathToFileURL(process.env.PLAYER_PATH||path.resolve(__dirname,'../index.html')).href+'?test');
        await page.waitForFunction(()=>window.preview || /error|fail|WebGL|Unable/i.test(document.querySelector('#loading').innerText),{},{timeout:40000});
        if(!await page.evaluate(()=>!!window.preview))throw Error(await page.locator('#loading').textContent());
        await f(page,out);
        if(errors.length)throw Error(errors.slice(0,2).join('\n'));
    }finally{
        await browser.close();
    }
}
module.exports=(f)=>run(f).catch(e=>{console.error(e);process.exitCode=1});
