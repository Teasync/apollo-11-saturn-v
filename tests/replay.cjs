// Read actual final framebuffer bytes immediately after drawing. A second
// round trip traverses every frame backwards after changing camera and time.
const assert=require('node:assert/strict');
require('./browser.cjs')(async page=>{
    const report=await page.evaluate(async pause=>{
        const {player:p,device:d}=preview,g=d.g;
        p.quality='high';p.resize(true);p.setPlayback(false);
        const frame=({t,mode,focus,station=0,pass=0,zoom=1,az=0,el=0,pan=0,lens=1})=>{
            p.mode=mode;p.focus=focus;p.presets[mode]=station;
            p.resetCamera();p.c[9]=zoom;p.c[7]=az;p.c[8]=el;p.c[12]=pass;p.c[11]=pan;p.c[22]=lens;
            p.seek(t);p.draw();
            let rgba=new Uint8Array(d.w*d.h*4);
            g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,rgba);
            const code=g.getError();
            if(code||g.isContextLost())throw new Error('WebGL '+code+' or lost context at '+t);
            let checksum=2166136261,sum=0;
            for(const n of new Uint32Array(rgba.buffer)){
                checksum=Math.imul(checksum^n,16777619);
                sum+=n&255;
            }
            const average=sum/(d.w*d.h);
            return {t,checksum:checksum>>>0,average:Math.round(average*1000)/1000};
        };
        const tests=[
            {t:-8.701,mode:2,focus:4,zoom:.113,pan:.48,az:.89,el:.096,lens:3.01},
            {t:162.659,mode:2,focus:0,zoom:.727,az:-.627,el:-.292,pan:-.128,lens:1.43},
            {t:162.969,mode:2,focus:1,zoom:1.3,az:.471,el:-.133},
            {t:165.28,mode:2,focus:2,zoom:1.08,az:-.31,el:-.311},
            {t:15512.38,mode:2,focus:7,zoom:.76,az:1.037,el:.183},
            {t:5.32,mode:0,station:7,focus:0,zoom:1.056},
            {t:-20,mode:2,focus:0,az:-.223,el:-.099,zoom:1.623,pan:-.011,lens:1.47},
            {t:-60,mode:2,focus:0},{t:-28,mode:2,focus:0},
            {t:-12.923,mode:2,focus:0,zoom:.43},{t:-6.06,mode:0,focus:0,station:0},{t:-5.45,mode:0,focus:0,station:1},
            {t:-3.412,mode:0,station:6,focus:0},{t:-2.837,mode:2,focus:0,zoom:.22,el:.14},
            {t:-2.626,mode:2,focus:0,zoom:.39,el:.09},{t:-1.901,mode:0,station:6,focus:0},
            {t:.42,mode:0,station:2,focus:0},{t:3.067,mode:2,focus:0},
            {t:5.08,mode:2,focus:0},{t:8.403,mode:2,focus:0,zoom:.221,el:-.41},
            {t:13.118,mode:2,focus:0,zoom:.7,az:.43},
            {t:18.91,mode:2,focus:0,zoom:3.65,el:.58},{t:37.6,mode:2,focus:0,zoom:2.7},
            {t:38.2,mode:2,focus:0,zoom:8.05,el:.99},{t:58.,mode:2,focus:0,zoom:4.75},
            {t:78.97,mode:0,focus:0,station:2},{t:95.8,mode:2,focus:0,zoom:6.11},
            {t:60.97,mode:2,focus:0,zoom:.659},
            {t:66.28,mode:1,focus:0,station:4,pass:66.3},
            {t:70.216,mode:2,focus:0},{t:83.,mode:1,focus:0,pass:83,station:5},
            {t:135.62,mode:2,focus:0,zoom:1.73,az:3.15,el:-.364},
            {t:144.3,mode:2,focus:0,zoom:1.759,az:.42,el:-.48},
            {t:65.84,mode:2,focus:0,zoom:.61,az:.713,el:.176},
            {t:142,mode:2,focus:0,zoom:.6},{t:161.74,mode:2,focus:1},{t:162.38,mode:2,focus:1},
            {t:168.3,mode:2,focus:1},{t:198.27,mode:2,focus:4},
            {t:441.,mode:2,focus:1},{t:544.13,mode:2,focus:1},
            {t:550.22,mode:1,focus:0,station:0},{t:699.743,mode:2,focus:5},
            {t:1204.62,mode:2,focus:2},{t:1216.04,mode:2,focus:2},
            {t:2613.09,mode:2,focus:0,az:.795,el:-.086},{t:3238.5,mode:2,focus:0,el:-.357},
            {t:4870.72,mode:2,focus:0,az:-1.608,el:-.087},{t:9301,mode:2,focus:0},
            {t:9857.256,mode:2,focus:5},{t:10010,mode:2,focus:0,el:.49},{t:10118.07,mode:2,focus:0,az:-2.061,el:-.117},
            {t:11186.7,mode:2,focus:0},{t:11825.9,mode:2,focus:0},
            {t:11828.,mode:2,focus:7,az:3.55529,el:-.79596,zoom:1.34},
            {t:11932.4,mode:2,focus:6,az:2.881,el:-.85,zoom:.403},
            {t:12016.,mode:2,focus:7,az:3.5675,el:-.8931,zoom:.486},
            {t:12239.6,mode:2,focus:6,az:.169,el:-.436,zoom:.532},
            {t:15441.2,mode:2,focus:7,az:2.376,el:-.8348,zoom:.934},
            {t:11929.6,mode:2,focus:6},{t:12243.1,mode:2,focus:7},
            {t:15433.2,mode:2,focus:0},{t:15543,mode:2,focus:5}];
        const forward=[],reverse=[];
        // Leave time for other GPU clients when measuring on a busy device.
        // Disarm the automatic photographic exposure between readbacks.
        async function take(which){
            const single=frame(which);
            if(pause>0){
                p.cancelStill();
                await new Promise(done=>setTimeout(done,pause));
            }
            return single;
        }
        for(const which of tests)forward.push(await take(which));
        await take({t:2.68,mode:0,focus:0,station:1});
        d.e.resetCaches();
        for(const which of tests.reverse())reverse.unshift(await take(which));
        return {resolution:[d.w,d.h],hdr:d.hdr,msaa:!!d.msaa,forward,reverse};
    },Number(process.env.PACE_MS||0));
    for(const frame of report.forward)assert.ok(frame.average>.02&&frame.average<254.95,'empty frame at '+frame.t);
    assert.deepStrictEqual(report.forward,report.reverse);
    assert.equal(new Set(report.forward.map(f=>f.checksum)).size,report.forward.length);
    if(process.env.FRAME_DIGEST)require('node:fs').writeFileSync(process.env.FRAME_DIGEST,JSON.stringify(report.forward));
    console.log(report.forward.length+' identical readback hashes on replay',report.resolution,'HDR',report.hdr,'MSAA',report.msaa);
});
