// Compare the distant passes with full sampling on a fixed-size target.
// Force a shadow rebuild after a turn to detect any invalid cache hit.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const {open,launch}=require('./site.cjs');
const mac=process.platform==='darwin';
const binary=process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
const views=[
    ['liftoff',4,0,1.4,14],['overhead',20,0,1.38,1],
    ['trail',32,0,1.38,1],['trail',46,0,1.33,1],['wide',58,1,1.33,12],
    ['weather',80,0,1.25,1],['press',83,0,0,.038,0,2],
    ['limb',143,0,.3,1],['close',40,0,.18,.26],['reverse',46,0,1.33,1]
];
async function test(){
    const browser=await chromium.launch({executablePath:binary,headless:true,
        args:['--mute-audio','--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,true,errors);
        page.setDefaultTimeout(75000);
        const {hdr}=await launch(page);
        await page.evaluate(()=>{
            const {device:d,player:p}=preview;
            p.setPlayback(false);p.audio.muted=true;p.shake=false;p.pacing.saver=false;
            const use=d.use,quad=d.quad;
            d.quad=function(name,target){
                if(name==='clouds')window.weatherWidth=target.w;
                return quad.call(this,name,target);
            };
            d.use=function(name){
                if(window.passes)passes.push(name);
                return use.call(this,name);
            };
        });
        for(const wide of [false,true]){
            if(wide)await page.setViewportSize({width:844,height:390});
            for(const view of views){
                const [name,t]=view;
                await page.evaluate(({view,wide})=>{
                    const [,t,az,el,z,m=2,v=0]=view,p=preview.player;
                    p.scrubbing=true;p.pacing.level=wide?4:3;
                    p.mode=m;p.presets[m]=v;p.focus=0;p.seek(t);
                    p.c.set([az,el,z,0,0],7);p.draw(true);
                },{view,wide});
                await page.waitForFunction(()=>!preview.player.needsRender&&!preview.player.awaitingAir);
                const result=await page.evaluate(()=>{
                    const {device:d,player:p}=preview,g=d.g;
                    p.cancelStill();
                    const image=()=>{
                        const a=new Uint8Array(d.w*d.h*4);
                        g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,a);
                        return a;
                    };
                    // Keep the same framebuffer, volume scale and shader tier.
                    d.dragging=false;d.render();const original=image();
                    d.dragging=true;window.passes=[];window.weatherWidth=0;d.render();
                    const motion=image(),active=passes;
                    let error=0,large=0;
                    for(let i=0;i<motion.length;i+=4){
                        let peak=0;
                        for(let j=0;j<3;j++){
                            const x=original[i+j]-motion[i+j];
                            error+=x*x;peak=Math.max(peak,Math.abs(x));
                        }
                        if(peak>8)large++;
                    }
                    // Camera-only update, then a repeat with all shadows rebuilt.
                    p.c[7]+=.014;d.render();window.passes=[];d.render();
                    const cached=image(),reused=!passes.includes('depth');
                    d.shadow.valid=d.padShadow.valid=false;
                    window.passes=[];d.render();const fresh=image();
                    const same=fresh.every((x,i)=>x===cached[i]);
                    const rebuilt=passes.includes('depth');
                    // Changing the flight state in either direction must also
                    // refresh the shadows and restore the original frame.
                    const t=p.c[0],az=p.c[7];
                    window.passes=[];p.c[0]=t+.011;d.render();
                    const advanced=passes.includes('depth');
                    p.c[0]=t;p.c[7]=az;d.render();
                    const replay=image().every((x,i)=>x===fresh[i]);
                    window.passes=null;
                    return {w:d.w,h:d.h,rms:Math.sqrt(error/(d.w*d.h*3)),large:large/(d.w*d.h),
                        wake:active.includes('resolveWake'),aerial:active.includes('aerial'),weatherWidth,
                        reused,rebuilt,same,advanced,replay,gl:g.getError(),lost:g.isContextLost()};
                });
                const info=JSON.stringify({name,t,...result});
                console.log(name,t,result.w+'x'+result.h,'RMS',result.rms.toFixed(3),
                    'pixels beyond 8/255',(100*result.large).toFixed(3)+'%');
                assert(!result.gl&&!result.lost&&result.same&&result.reused&&result.rebuilt,info);
                assert(result.advanced&&result.replay,info);
                assert(result.rms<1&&result.large<.002,info);
                if(name==='trail')assert(result.wake,info);
                if(name==='weather'&&hdr)assert(result.aerial&&result.weatherWidth===(result.w>>1),info);
                if(name==='limb'&&hdr)assert(result.aerial&&result.weatherWidth===result.w,info);
                if(name==='press'||name==='close')assert(!result.aerial&&!result.wake,info);
            }
            const paused=await page.evaluate(()=>{
                const {device:d,player:p}=preview;
                window.passes=[];p.scrubbing=false;p.draw(true);p.cancelStill();
                return !d.motion&&!passes.includes('resolveWake')&&!passes.includes('aerial')&&!d.g.getError();
            });
            assert(paused,'Pause did not restore full detail');
        }
        assert.deepEqual(errors,[]);
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
