// Record requested texels and buffer stores, without relying on GPU or
// browser-private counters. This is a logical allocation estimate. The
// actual resident set can differ due to tiling, compression and copies.
const {chromium}=require('playwright');
const {open,launch}=require('./site.cjs');
const assert=require('node:assert/strict');
const chrome=process.env.CHROME_PATH||(process.platform==='darwin'?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);

function recorder(){
    const memory=new Map(),bound=new Map(),g=WebGL2RenderingContext.prototype;
    const levels=new Map(),typeSize=new Map([
        [g.R8,1],[g.RG8,2],[g.RGBA8,4],[g.RGBA16F,8],[g.RG16F,4],
        [g.RGBA32F,16],[g.DEPTH_COMPONENT24,4],[g.DEPTH_COMPONENT32F,4],[g.RGBA,4],[g.R16F,2],[g.RG32F,8]
    ]);
    let texture=g.TEXTURE0,peak=0;
    const sum=()=>[...memory.values()].reduce((a,b)=>a+b.bytes,0);
    function add(ref,data){
        if(!ref)return;
        memory.set(ref,data);
        peak=Math.max(sum(),peak);
    }
    function intercept(name,f){
        const orig=g[name];
        g[name]=function(...args){
            const result=orig.apply(this,args);
            f(...args);
            return result;
        }
    }
    function textureSize(t,n,fmt,w,h,d=1){
        let bytes=0;
        const size=typeSize.get(fmt);
        if(!size)throw Error('Unknown texel type '+fmt);
        for(let i=0;i<n;i++)bytes+=Math.max(1,w>>i)*Math.max(1,h>>i)*(t===g.TEXTURE_3D?Math.max(1,d>>i):d)*size;
        return bytes;
    }
    const handle=t=>bound.get(t+texture*100000);
    const store=(t,n,fmt,w,h,d=1)=>{
        const bytes=textureSize(t,n,fmt,w,h,d);
        const ref=handle(t);
        levels.set(ref,[t,1+Math.floor(Math.log2(Math.max(w,h,d))),fmt,w,h,d]);
        add(ref,{kind:'texture',label:[w,h,d,fmt].join('x'),bytes});
    };
    intercept('activeTexture',unit=>texture=unit);
    intercept('bindTexture',(t,ref)=>bound.set(t+texture*100000,ref));
    intercept('texImage2D',(...args)=>{
        const [t,k,fmt,w,h,bitmap]=args;
        if(k)return;
        store(t,1,fmt,args.length===6?bitmap.width:w,args.length===6?bitmap.height:h);
    });
    intercept('texImage3D',(t,k,fmt,w,h,d)=>{if(!k)store(t,1,fmt,w,h,d)});
    intercept('texStorage2D',store);intercept('texStorage3D',store);
    intercept('generateMipmap',t=>{
        const ref=handle(t),row=memory.get(ref);
        if(row&&levels.has(ref))add(ref,{...row,bytes:textureSize(...levels.get(ref))});
    });
    intercept('bindRenderbuffer',(t,ref)=>bound.set(t,ref));
    intercept('bindBuffer',(t,ref)=>bound.set(t,ref));
    intercept('renderbufferStorageMultisample',(t,n,fmt,w,h)=>add(bound.get(t),{kind:'msaa',bytes:typeSize.get(fmt)*w*h*n}));
    intercept('bufferData',(t,data)=>add(bound.get(t),{kind:'buffer',bytes:data.byteLength??data}));
    for(const kind of ['Texture','Renderbuffer','Buffer'])intercept('delete'+kind,ref=>{memory.delete(ref);levels.delete(ref)});
    window.measureStore=()=>{
        const mb=n=>Math.round(n*1e-5)*.1;
        const d=preview.device;
        const grouped=new Map();
        const names=new Map(Object.entries(d.tex).map(([name,ref])=>[ref,name]));
        for(const [name,obj] of Object.entries({shadow:d.shadow,wideShadow:d.padShadow}))names.set(obj.depth,name);
        for(const x of d.fluid.slots)for(const ref of [x.density,x.velocity,x.products])names.set(ref,'pad');
        for(const x of d.startup.slots)names.set(x.tex,'start');
        for(const x of d.vents.slots)names.set(x.tex,'vents');
        for(const [ref,row] of memory){
            const k=names.get(ref)||row.kind;
            grouped.set(k,(grouped.get(k)||0)+row.bytes);
        }
        const live=d.air.storage();
        const cache=live.decoded;
        return {gpu:+mb(sum()).toFixed(1),peak:+mb(peak).toFixed(1),count:memory.size,
            wasm:+mb(d.memory.byteLength).toFixed(1),series:+mb(cache).toFixed(1),
            waiting:+mb(live.compressed).toFixed(1),
            stores:Object.fromEntries([...grouped].sort((a,b)=>b[1]-a[1]).map(([k,n])=>[k,+mb(n).toFixed(1)]))};
    };
}
async function test(){
    const browser=await chromium.launch({executablePath:chrome,headless:true,
        args:['--enable-webgl',process.platform==='darwin'?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    try{
        const errors=[],page=await open(browser,!process.argv.includes('--desktop'),errors);
        await page.addInitScript(recorder);
        await launch(page);
        if(process.argv.includes('--survey')){
            // Measure lifetime over a forward and backward traversal. Do
            // the actual allocations and uploads, leaving expensive draws
            // to the separate rendering and exact replay suites.
            await page.evaluate(()=>{
                const d=preview.device;
                for(const name of ['drawElements','drawArrays','drawArraysInstanced','blitFramebuffer','clear'])
                    d.g[name]=()=>{};
                preview.player.scrubbing=true;
            });
            for(const mode of (process.argv.includes('--cinema')?['cinema']:['high'])){
                for(const t of [-20,-6.4,-2.55,4,17,66.28,88,135,162.7,500,701,3822,10010,15000,66.3,5,-2.55,-55]){
                    await page.evaluate(([q,t])=>{
                        const p=preview.player;
                        if(p.quality!==q){p.quality=q;p.resize(true)}
                        p.seek(t);p.draw(true);
                    },[mode,t]);
                    await page.waitForFunction(()=>preview.player.failed||!preview.player.awaitingAir);
                    const r=await page.evaluate(()=>{
                        const p=preview.player,d=p.gpu,g=d.g;
                        p.draw();
                        return {err:g.getError(),failed:p.failed,...window.measureStore()};
                    });
                    assert(!r.failed&&!r.err,JSON.stringify(r));
                    console.log(mode,t,'GPU',r.gpu,'cache',r.series,'queued',r.waiting,'wasm',r.wasm,'peak',r.peak,'logical MB',
                        process.argv.includes('--detail')?JSON.stringify(r.stores):'');
                }
            }
            assert(!errors.length,errors.join('\n'));
            return;
        }
        for(const mode of ['auto','high','cinema','fast','high']){
            const record=await page.evaluate(async mode=>{
                const {player:p,device:d}=preview;
                p.scrubbing=true;
                p.quality=mode;p.resize(true);p.seek(-20);p.draw();
                d.render();const g=d.g;
                const buffer=new Uint8Array(4);
                g.readPixels(d.w>>1,d.h>>1,1,1,g.RGBA,g.UNSIGNED_BYTE,buffer);
                return {w:d.w,h:d.h,failed:!!p.failed,err:g.getError(),...window.measureStore()};
            },mode);
            assert(!record.failed&&!record.err,JSON.stringify(record));
            const {stores,...stats}=record;
            console.log(mode,JSON.stringify(stats));
            if(mode==='auto')console.log('Logical MB',JSON.stringify(stores));
        }
        assert(!errors.length,errors.join('\n'));
    }finally{await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1});
