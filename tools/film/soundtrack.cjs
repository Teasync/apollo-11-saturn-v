// Render the exact camera path against the player's C++-driven sound
// graph. Record float samples before final mixdown. Voice recordings
// are cued separately at their natural speeds in the film.
const fs=require('node:fs'),path=require('node:path');
const assert=require('node:assert/strict');
const {edit,track,duration,fps}=require('./sequence.cjs');
const hz=48000,perFrame=4,clockHz=fps*perFrame;
const output=path.resolve(process.env.SHOTS||process.cwd(),process.env.MIX_DIR||'mix');
// Give each camera an independent lead-in and tail. Keep the lens
// fixed at its endpoint outside the cut and continue the flight clock.
// The sound editor can carry the previous listener past a picture cut
// without triggering another listener's launch impulse too early.
const pad=24;
const every=[],takes=[];
for(const s of edit){
    // The last audible take watches the empty S-IC. The camera in all
    // subsequent shots stays above the engine's acoustic horizon.
    if(s.t0>200)break;
    const start=every.length/perFrame;
    // Keep the close engine microphone through the acoustic travel time
    // to the camera 914 m away. Each microphone keeps its own clock.
    const tail=s.name==='F-1 start'?3*fps:pad;
    for(let i=-pad*perFrame;i<(s.length+tail)*perFrame;i++){
        const f=s.start+i/perFrame;
        const c=track(s,f);
        if(f<s.start||f>=s.end){
            const dt=f<s.start?(f-s.start)/fps:(f-s.end)/fps;
            c[0]+=(s.name==='Center engine cutoff'&&dt<0?.077:1.)*s.rate*dt;
        }
        c[1]=16/9;c[2]=3840;c[3]=2160;c[19]=s.rate;
        every.push({id:s.id,c});
    }
    takes.push({id:s.id,name:s.name,from:start+pad,start:s.start,end:s.end,met:s.t0,rate:s.rate,tail});
}
const seconds=every.length/clockHz;
require(process.env.SOUND_ONLY?'../../tests/listen.cjs':'../../tests/browser.cjs')(async(page,out)=>{
    fs.mkdirSync(output,{recursive:true});
    const {history,channels,peak}=await page.evaluate(async({hz,clockHz,every,duration})=>{
        const {player:p,device:d}=preview,c=d.ctrl,e=d.e,state=d.state;
        p.setPlayback(false);p.tick=()=>{};p.needsRender=false;
        const backup=c.slice();
        const context=new OfflineAudioContext(2,hz*duration,hz);
        const audio=new p.audio.constructor(e);
        await audio.prepare(context);
        audio.comms=false;audio.volume=.82;
        let shot=-1,lastSound=0;
        const history=[];
        for(let i=0;i<every.length;++i){
            const row=every[i];
            c.set(row.c);
            e.sample();
            if(!state.every(Number.isFinite))throw Error('Invalid listener at '+i);
            const t=i/clockHz;
            const level=Math.max(state[12],state[13],state[37],state[39]);
            if(level>1e-5&&state[8]<74000)lastSound=t;
            if(i%2===0)history.push([t,row.id,c[0],state[8],state[10],state[11],state[12],state[13],
                state[14],state[15],state[35],state[36],state[37],state[38],state[39]]);
            // Leave the high-altitude vehicles silent. Let the echo paths
            // decay naturally before skipping inaudible parameter changes.
            if(t<=lastSound+2.||shot!==row.id)
                audio.update(c[0],c[19],true,state,row.id!==shot,t);
            shot=row.id;
        }
        c.set(backup);e.sample();
        const rendered=await context.startRendering(),channels=[];
        let peak=0;
        for(let k=0;k<2;k++){
            const s=rendered.getChannelData(k);
            const bytes=new Uint8Array(s.buffer);
            const data=[];
            for(let i=0;i<s.length;i++)peak=Math.max(peak,Math.abs(s[i]));
            // Pack 24 KiB blocks independently. Chunk size is divisible by
            // three, so concatenation is safe without intervening padding.
            for(let i=0;i<bytes.length;i+=24576)
                data.push(btoa(String.fromCharCode(...bytes.subarray(i,i+24576))));
            channels.push(data.join(''));
        }
        return {peak,history,channels};
    },{hz,clockHz,every,duration:seconds});
    const length=Math.round(hz*seconds);
    const floats=channels.map(s=>{
        const b=Buffer.from(s,'base64');
        assert.equal(b.length,length*4);
        return new Float32Array(b.buffer,b.byteOffset,length);
    });
    const result=new Float32Array(length*2);
    let last=0;
    for(let i=0;i<length;i++)for(let ch=0;ch<2;ch++){
        const v=floats[ch][i];
        if(Math.abs(v)>1.e-6)last=i;
        result[2*i+ch]=v;
    }
    assert(Number.isFinite(peak)&&peak>.012);
    assert(last>hz*38&&last<length-hz,'Exterior sound must fade into vacuum');
    fs.writeFileSync(path.join(output,'handles.f32'),Buffer.from(result.buffer));
    fs.writeFileSync(path.join(output,'takes.json'),JSON.stringify({
        fields:'time shot met altitude emission range rumble wind transmission drive bearing shock_age shock splash_age splash'.split(' '),
        clockHz:clockHz/2,hz,peak,last:last/hz,duration,fps,pad,takes,history}));
    console.log('Recorded natural sound',length,'samples per channel, peak',peak,'last nonzero sample time with handles',last/hz);
});
