// The offline camera uses the same C++ scene and all the same render passes
// as the player. The live clock is stopped so the cost of any one frame
// cannot affect flight time, audio timing or future shutter samples.
async function arm(page,width,height,quality=3,antialias=true){
    return page.evaluate(async({width,height,quality,antialias})=>{
        const {device:d,player:p}=preview,g=d.g;
        p.setPlayback(false);
        p.tick=()=>{};
        p.needsRender=false;
        p.scrubbing=false;
        d.dragging=false;d.adaptive=false;
        d.w=0;d.ctrl[13]=quality;
        d.size(width,height);
        if(!antialias)d.msaa=null;
        if(!d.hdr||!d.linear||g.isContextLost())throw Error('Offline camera requires HDR and linear filtering');
        if(d.canvas.width!==width||d.canvas.height!==height||g.drawingBufferHeight!==height||
            g.drawingBufferWidth!==width)throw Error('Camera dimensions changed');
        if(g.getError())throw Error('GPU allocation error');
        const debug=g.getExtension('WEBGL_debug_renderer_info');
        return {hdr:d.hdr,msaa:!!d.msaa,width,height,quality,renderer:debug&&g.getParameter(debug.UNMASKED_RENDERER_WEBGL)};
    },{width,height,quality,antialias});
}
function shutter(n){
    // A stratified one-dimensional exposure clock with two decorrelated
    // gate dimensions. All samples have equal weight. The gate centroid is
    // exactly at the pixel centre, including non-power-of-two shot budgets.
    const radical=(i,b)=>{
        let value=0,mult=1/b;
        while(i>0){value+=(i%b)*mult;mult/=b;i=Math.floor(i/b)}
        return value;
    };
    const ordered=b=>Array.from({length:n},(_,i)=>i).sort((i,j)=>radical(i+1,b)-radical(j+1,b));
    const x=ordered(2),y=ordered(3);
    return Array.from({length:n},(_,i)=>({
        x:(x.indexOf(i)+.5)/n-.5,y:(y.indexOf(i)+.5)/n-.5,
        offset:(i+.5)/n-.5,phase:((i+.5)*.61803398874989)%1,
        first:i===0,last:i===n-1,weight:1/n
    }));
}
async function expose(page,frame,controls,mode='png',lens={}){
    const n=controls.length,sub=shutter(n);
    const step=n>1?(controls.at(-1)[0]-controls[0][0])/(n-1):0;
    const angles=Array.from({length:n},(_,i)=>i);
    // Equal-area quadrature of a circular pupil, decorrelated from the
    // time and pixel dimensions. Translate by the centroid of this set
    // so a static subject doesn't wander when sample counts change.
    const gcd=(a,b)=>b?gcd(b,a%b):a;
    let stride=7;
    while(gcd(stride,n)>1)stride++;
    const disks=angles.map(i=>{
        const k=angles[(i*stride)%n];
        const radius=Math.sqrt((k+.5)/n),theta=i*2.399963229728653;
        return [radius*Math.cos(theta),radius*Math.sin(theta)];
    });
    const mean=j=>disks.reduce((s,d)=>s+d[j],0)/n;
    const mx=mean(0),my=mean(1);
    for(let i=0;i<n;i++)Object.assign(sub[i],{
        lx:disks[i][0]-mx,ly:disks[i][1]-my,
        iris:lens.iris??4,height:lens.height??.025,focus:lens.focus??0,
        ice:lens.ice??(n>1?3:1),step
    });
    return page.evaluate(({frame,controls,sub,mode})=>{
        const {device:d}=preview,g=d.g;
        const start=performance.now();
        const part=new Float32Array(4);
        let barriers=0;
        for(let k=0;k<controls.length;k++){
            const data=controls[k];
            d.ctrl.set(data);
            const tick=sub[k];tick.frame=frame;
            d.render(tick);
            // Bound the outstanding work even for a close-up covering
            // millions of reflective fragments. A floating-point read
            // synchronizes the accumulated target on tile-based GPUs.
            const chunk=data[0]>=11500?1:2;
            if(!tick.last&&(k+1)%chunk===0){
                g.readPixels(d.w>>1,d.h>>1,1,1,g.RGBA,g.FLOAT,part);
                barriers++;
                if(g.isContextLost()||g.getError()!==g.NO_ERROR||!part.every(Number.isFinite))
                    throw Error('Failed HDR sample '+k+' at frame '+frame);
            }
        }
        const queued=performance.now();
        const pixel=new Uint8Array(4);
        g.readPixels(d.w>>1,d.h>>1,1,1,g.RGBA,g.UNSIGNED_BYTE,pixel);
        if(pixel[3]!==255)throw Error('Empty GPU result at frame '+frame);
        const read=performance.now();
        let data;
        if(mode==='png'||mode==='jpg'){
            data=d.canvas.toDataURL(mode==='png'?'image/png':'image/jpeg',.992).split(',')[1];
        }else if(mode==='raw'){
            const rgba=new Uint8Array(d.w*d.h*4);
            g.readPixels(0,0,d.w,d.h,g.RGBA,g.UNSIGNED_BYTE,rgba);
            data=rgba.toBase64();
        }else if(mode!=='none')throw Error('Unknown capture mode '+mode);
        const done=performance.now();
        if(g.isContextLost())throw Error('Context lost during exposure');
        const err=g.getError();
        if(err)throw Error('Offline WebGL '+err+' at MET '+d.ctrl[0]);
        return {data,pixel:[...pixel],barriers,queue:queued-start,render:read-start,encode:done-read,draws:d.count};
    },{frame,controls,sub,mode});
}
function camera(control){
    const key=new Array(24).fill(0);
    key[4]=2;key[9]=1;key[12]=20;key[13]=3;key[14]=key[15]=key[18]=1;
    key[20]=.18;key[23]=1;
    Object.assign(key,control);
    return key;
}
module.exports={arm,shutter,expose,camera};

