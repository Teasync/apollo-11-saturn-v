// Exercise the normal and minimum texture paths, including a real WebGL
// context loss and resource rebuild at a non-default time and camera.
const assert=require('node:assert/strict');
require('./browser.cjs')(async page=>{
    const sample=()=>page.evaluate(()=>{
        const {player:p,device:d}=preview,g=d.g;
        p.draw();
        const pixels=new Uint8Array(d.w*d.h*4);
        g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,pixels);
        let sum=0,code=0;
        for(const n of new Uint32Array(pixels.buffer)){
            code=Math.imul(31,code)+n|0;
            sum+=n&255;
        }
        return {sum,code,err:g.getError(),hdr:d.hdr,w:d.w,h:d.h,weather:d.weatherWidth,limit:d.limit};
    });
    async function reset(){
        await page.evaluate(()=>{
            const p=preview.player;
            p.seek(5.789);p.c[7]=-.66;p.c[8]=.225;p.draw();
        });
        const info=await sample();
        assert.equal(info.err,0);assert(info.sum>0);
        const canLose=await page.evaluate(()=>{
            const ext=preview.device.g.getExtension('WEBGL_lose_context');
            if(ext){
                window.lost=ext;
                const p=preview.player;
                const before={time:p.time,ticket:p.nextTick,still:p.still};
                ext.loseContext();
                // Force a due exposure in the gap before contextlost.
                p.tick(performance.now()+500);p.draw(true);p.resize(true);
                if(p.failed||p.time!==before.time||p.nextTick!==before.ticket||p.still!==before.still)
                    throw Error('Stale graphics work ran before contextlost');
                return true;
            }
            return false;
        });
        if(canLose){
            await page.waitForFunction(()=>preview.player.failed);
            await page.waitForTimeout(380);
            await page.evaluate(()=>window.lost.restoreContext());
            await page.waitForFunction(()=>!preview.player.failed,{},{timeout:35000});
            const again=await sample();
            assert.deepEqual(info,again);
        }
        return {...info,restored:canLose};
    }
    console.log('Regular device',await reset());
    await page.addInitScript(()=>{
        const proto=WebGL2RenderingContext.prototype;
        const {getParameter,getExtension}=proto;
        proto.getExtension=function(ext){
            if(ext==='EXT_color_buffer_float'||ext==='EXT_texture_filter_anisotropic')return null;
            return getExtension.call(this,ext);
        };
        proto.getParameter=function(n){
            if(n===this.MAX_TEXTURE_SIZE||n===this.MAX_RENDERBUFFER_SIZE)return 2048;
            if(n===this.MAX_3D_TEXTURE_SIZE)return 256;
            return getParameter.call(this,n);
        };
    });
    await page.reload();
    await page.waitForFunction(()=>!!window.preview,{},{timeout:35000});
    const x=await reset();
    assert.equal(x.limit,2048);assert.equal(x.weather,192);assert(!x.hdr);
    console.log('Reduced texture limits and SDR',x);
});
