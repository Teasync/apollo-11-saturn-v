// Supplement to the mission edit. The camera follows S-IC through
// water entry. Use this shot to check reflections, occlusion and spray
// during a slow pass and at normal speed. Run in a fresh SHOTS directory.
const {camera,arm,expose,shutter}=require('./capture.cjs');
const fs=require('node:fs'),crypto=require('node:crypto'),path=require('node:path');
const assert=require('node:assert/strict');
const frames=288,rate=24,clock=96,hz=48000;
const cuts=[
    [0,54,540.98,543.28,[0.46,0.423,0.91,1.64,0.984],[0.583,0.139,0.745,1.62,0.96],18,151],
    [54,111,543.28,543.83,[1.658,-0.24,1.04,1.31,0.954],[1.758,-0.27,0.956,1.26,0.925],22,154],
    [111,180,543.83,545.755,[-2.18,0.006,1.162,1.17,0.969],[-2.333,0.179,1.337,1.17,0.852],18,144],
    [180,288,545.755,550.737,[2.32,0.434,1.066,1.115,0.785],[2.737,0.884,1.748,1.19,0.967],18,166]
];
const width=1920,height=1080;
function controls(n){
    const index=cuts.findIndex(s=>s[0]<=n&&s[1]>n);
    const [lo,hi,t,u,a,b]=cuts[index],f=(n-lo)/(hi-lo);
    const [yaw,tilt,zoom,lens,exposure]=a.map((v,i)=>v+(b[i]-v)*f);
    const speed=(u-t)*rate/(hi-lo);
    const ctl=camera({0:t+(u-t)*f,1:width/height,2:width,3:height,4:2,6:1,7:yaw,8:tilt,
        9:zoom,18:exposure,19:speed,22:lens,23:0});
    return {index,ctl};
}
require('../../tests/browser.cjs')(async(page,out)=>{
    console.log(await arm(page,width,height,3));
    const file=s=>path.join(out,s);
    const audio=await page.evaluate(async({points,clock,hz,duration})=>{
        const {player:p,device:d}=preview,c=d.ctrl,e=d.e,state=d.state;
        const context=new OfflineAudioContext(2,hz*duration,hz);
        const mix=new p.audio.constructor(e);
        await mix.prepare(context);
        mix.comms=false;
        const before=c.slice();
        let last=-1,onset=null;
        for(let i=0;i<points.length;i++){
            const {index,ctl}=points[i];
            c.set(ctl);
            e.sample();
            const time=i/clock;
            if(state[39]>.01&&state[38]>.0&&onset===null)onset=time;
            mix.update(c[0],c[19],true,state,index!==last,time);
            last=index;
        }
        c.set(before);e.sample();
        const result=await context.startRendering();
        const a=result.getChannelData(0),b=result.getChannelData(1);
        const stereo=new Float32Array(a.length*2);
        let peak=0,sum=0;
        for(let i=0;i<a.length;i++){
            peak=Math.max(peak,Math.abs(a[i]),Math.abs(b[i]));
            sum+=a[i]*a[i]+b[i]*b[i];
            stereo[2*i]=a[i];stereo[2*i+1]=b[i];
        }
        return {data:new Uint8Array(stereo.buffer).toBase64(),peak,onset,rms:Math.sqrt(sum/stereo.length)};
    },{points:Array.from({length:clock*frames/rate},(_,n)=>controls(n*rate/clock)),clock,hz,duration:frames/rate});
    const pcm=Buffer.from(audio.data,'base64');
    delete audio.data;console.log('Stereo',audio);
    assert(audio.onset>4&&audio.onset<7.1&&audio.peak>.003&&audio.rms>.0002&&pcm.length===hz*frames/rate*8);
    fs.writeFileSync(file('sound.f32'),pcm,{flag:'wx'});
    fs.writeFileSync(file('angles.json'),JSON.stringify({cuts,audio,frames,width,height,rate,hz}),{flag:'wx'});
    const t=Date.now();
    for(let i=0;i<frames;i++){
        const {index,ctl}=controls(i+.5);
        const [,end,,,,,samples,angle]=cuts[index];
        const inputs=shutter(samples).map(({offset})=>controls(i+.5+offset*angle/360).ctl);
        const image=await expose(page,i,inputs,'png',{iris:5.6,ice:1});
        const bytes=Buffer.from(image.data,'base64');
        const digest=crypto.createHash('sha256').update(bytes).digest('hex');
        fs.writeFileSync(file(String(i).padStart(5,'0')+'.png'),bytes,{flag:'wx'});
        fs.appendFileSync(file('frames.ndjson'),JSON.stringify({i,index,met:ctl[0],samples,digest,bytes:bytes.length})+'\n');
        if(i%12===0||i===end-1)console.log(i,'angle',index,ctl[0].toFixed(3),'elapsed',Math.round((Date.now()-t)/1000));
    }
});
