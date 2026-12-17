// Render the real graph without user gestures, speakers or a realtime clock.
// Set RECORD_AUDIO=1 and SHOTS to retain local 24 kHz stereo WAVs.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
function wavePCM(pcm,fsHz=24000,channels=2){
    const w=Buffer.alloc(44);
    w.write('RIFF');w.writeUInt32LE(pcm.length+36,4);
    w.write('WAVEfmt ',8);w.writeUInt32LE(16,16);w.writeUInt16LE(1,20);
    w.writeUInt16LE(channels,22);w.writeUInt32LE(fsHz,24);
    w.writeUInt32LE(fsHz*channels*2,28);w.writeUInt16LE(channels*2,32);
    w.writeUInt16LE(16,34);w.write('data',36);w.writeUInt32LE(pcm.length,40);
    return Buffer.concat([w,pcm]);
}
async function render(page,options){
    return page.evaluate(async({start,duration=4,mode=2,preset=0,focus=0,pass=80,rate=1,
        comms=false,effects=true,record=false,reel=false,from=0,fps=60})=>{
        const {player:p,device:d}=preview,e=d.e,c=d.ctrl,state=d.state;
        const backup=c.slice();
        const hz=24000;
        const mix=new p.audio.constructor(e);
        const context=new OfflineAudioContext(2,Math.round(hz*duration),hz);
        await mix.prepare(context);
        mix.comms=comms;
        c[4]=mode;c[5]=preset;c[6]=focus;c[12]=pass;
        let firstRoar=null,maxRumble=0,boom=null,water=null,previous=null;
        for(let i=0;i<duration*fps;++i){
            const clock=i/fps;
            let force=i===0;
            if(reel){
                c[0]=reelAdvance(cuts[0].t,from+clock);
                const f=reelFrame(c[0]);
                c[4]=f.mode;c[5]=f.preset;c[6]=f.focus;c[7]=f.yaw;
                c[8]=f.el;c[9]=f.zoom;c[11]=f.pan;c[12]=f.pass;
                rate=f.shot.scale;
                force=previous!==f.shot;previous=f.shot;
            }else c[0]=start+rate*clock;
            c[19]=rate;e.sample();
            if(!Array.from(state).every(Number.isFinite))throw Error('nonfinite listener');
            if(!effects){state[37]=0;state[39]=0;}
            if(state[12]>.001&&firstRoar===null)firstRoar=c[0];
            if(state[37]>.01&&state[36]>=0&&boom===null)boom=c[0]-state[36];
            if(state[39]>.01&&state[38]>=0&&water===null)water=c[0]-state[38];
            maxRumble=Math.max(maxRumble,state[12]);
            mix.update(c[0],rate,true,state,force,clock);
        }
        c.set(backup);e.sample();
        const buf=await context.startRendering();
        const a=buf.getChannelData(0),b=buf.getChannelData(1);
        let peak=0,square=0,diff=0;
        const envelope=[],step=hz/5;
        const pcm=record?new Int16Array(a.length*2):null;
        for(let i=0;i<a.length;i++){
            peak=Math.max(peak,Math.abs(a[i]),Math.abs(b[i]));
            let v=(a[i]**2+b[i]**2)*.5;
            square+=v;diff+=(a[i]-b[i])**2;
            let j=Math.floor(i/step);
            envelope[j]=(envelope[j]||0)+v/step;
            if(record){
                pcm[2*i]=Math.round(32767*Math.min(1,Math.max(-1,a[i])));
                pcm[2*i+1]=Math.round(32767*Math.min(1,Math.max(-1,b[i])));
            }
        }
        let bytes='';
        if(record){
            const raw=new Uint8Array(pcm.buffer);
            for(let i=0;i<raw.byteLength;i+=32768)bytes+=String.fromCharCode(...raw.subarray(i,i+32768));
        }
        return {peak,rms:Math.sqrt(square/a.length),stereo:Math.sqrt(diff/a.length),bytes:btoa(bytes),
            envelope:envelope.map(v=>Math.round(Math.sqrt(v)*1e4)/1e4),firstRoar,maxRumble,boom,water};
    },options);
}
// Exercise the live transport at common hardware rates, including a
// slow mobile animation clock. Inspect the signal after the compressor.
async function switches(page,hz,fps){
    const rows=await page.evaluate(async({hz,fps})=>{
        const {player:p,device:d}=preview,{ctrl:c,e,state}=d;
        const backup=c.slice();
        const mix=new p.audio.constructor(e);
        // Each section lasts one wall-clock second. Include a jump from
        // a loud flyby to space as well as transport and mute releases.
        const cues=[
            [-4,0,4,1,'radio'],[1,0,4,1],[2,0,4,1,'pause'],
            [80,1,5,1],[712,2,0,1],[81,1,5,-1],[1,2,0,1,'mute'],
            [2,2,0,-1],[1,2,0,.5],[712,2,0,1]
        ];
        const context=new OfflineAudioContext(2,hz*cues.length,hz);
        await mix.prepare(context);
        const info=[];
        try{
            cues.forEach(([time,mode,preset,rate,cmd],n)=>{
                c[4]=mode;c[5]=preset;c[12]=80;c[19]=rate;
                mix.muted=cmd==='mute';mix.comms=cmd==='radio';
                for(let j=0;j<fps;j++){
                    c[0]=time+rate*j/fps;e.sample();
                    mix.update(c[0],rate,cmd!=='pause',state,j===0,n+j/fps);
                }
                const active=[...mix.voices,...Object.values(mix.effects)].filter(v=>v.node);
                info.push({time,mode,rate,cmd,radio:!!mix.radio,active:active.length});
            });
        }finally{c.set(backup);e.sample()}
        const buf=await context.startRendering();
        const left=buf.getChannelData(0),right=buf.getChannelData(1);
        for(const [i,row] of info.entries()){
            const start=i*hz;
            let power=0,peak=0;
            // Ignore the initial release of the preceding signal for
            // the RMS check, but include it in the overload check.
            for(let j=0;j<hz;j++){
                const l=left[start+j],r=right[start+j];
                peak=Math.max(peak,Math.abs(l),Math.abs(r));
                if(j>=hz/5)power+=l*l+r*r;
            }
            row.peak=peak;row.rms=Math.sqrt(power/(1.6*hz));
        }
        return info;
    },{hz,fps});
    for(const row of rows){
        const quiet=row.time>700||row.cmd==='pause'||row.cmd==='mute';
        assert.ok(row.peak<1,JSON.stringify(row));
        assert.ok(quiet?row.rms<.0001:row.rms>.002,JSON.stringify(row));
        assert.equal(row.active===0,quiet);
        assert.equal(row.radio,row.cmd==='radio');
    }
    console.log(hz+' Hz, '+fps+' fps, RMS',rows.map(v=>v.rms.toFixed(4)).join(' '));
    return rows;
}
if(require.main===module)require(process.env.SOUND_ONLY?'./listen.cjs':'./browser.cjs')(async(page,out)=>{
    const test=async(name,opts)=>{
        const r=await render(page,{...opts,record:!!process.env.RECORD_AUDIO});
        if(r.bytes)fs.writeFileSync(path.join(out,name+'.wav'),wavePCM(Buffer.from(r.bytes,'base64')));
        assert.ok(Number.isFinite(r.peak)&&r.peak<1.02,'level '+name+' '+r.peak);
        console.log(name,'peak',r.peak.toFixed(4),'rms',r.rms.toFixed(5),'onset',r.water??r.boom??r.firstRoar);
        return r;
    };
    const close=await test('ignition',{start:-10,duration:23,comms:true});
    const distant=await test('shore',{start:-10,duration:29,mode:0,preset:2});
    const fly=await test('sonic',{start:78,duration:5,mode:1,preset:5});
    const clean=await test('nosonic',{start:78,duration:5,mode:1,preset:5,effects:false});
    const splash=await test('splash',{start:542,duration:8,focus:1});
    const reverse=await test('rewind',{start:12,duration:7,rate:-1});
    const dark=await test('orbit',{start:710,duration:1});
    assert.ok(close.rms>.015&&close.stereo>.001&&close.firstRoar<0);
    assert.ok(distant.firstRoar>close.firstRoar+5);
    assert.ok(fly.boom>79.6&&fly.boom<81&&fly.peak>clean.peak);
    assert.ok(splash.water>543.7&&splash.water<545&&splash.rms>.001&&splash.maxRumble===0);
    assert.ok(reverse.rms>.01);
    assert.equal(dark.peak,0);
    const a=await switches(page,44100,20),b=await switches(page,48000,30);
    for(let i=0;i<a.length;i++){
        if(a[i].rms<=.0001)continue;
        const delta=20*Math.log10(a[i].rms/b[i].rms);
        assert.ok(Math.abs(delta)<3,'Changed level at cue '+i+' by '+delta+' dB');
    }
});
module.exports={render,wavePCM};
