// Synthesis lives in C++. This graph is shared by the realtime player and
// an OfflineAudioContext so the same listener can drive an exported film.
const pcmForEngine=new WeakMap();
class Soundstage{
    // Assemble the pressure records before Play becomes available. Yield
    // between Wasm passes so the loader and shader compiler can run. Audio
    // hardware stays asleep until a gesture, including in mobile Safari.
    static async preload(e){
        if(pcmForEngine.has(e))return;
        const n=e.synthSteps();
        for(let i=0;i<n;i++){
            await new Promise(r=>setTimeout(r,0));
            const ptr=e.synthStep(i);
            if(ptr){pcmForEngine.set(e,ptr);return}
        }
        throw Error('Could not prepare the sound field');
    }
    constructor(engine){
        this.e=engine;
        this.volume=.72;
        this.muted=false;
        this.comms=true;
        this.voices=[];
        this.active=false;
        this.lastTime=-100;
        this.effects={};
        this.reversed=[];
    }
    async enable(){
        if(this.ac){
            if(this.ac.state==='suspended')await this.ac.resume();
            return;
        }
        const Audio=window.AudioContext||window.webkitAudioContext;
        if(!Audio)return;
        const ac=this.ac=new Audio({latencyHint:'interactive'});
        await ac.resume();
        return this.prepare(ac);
    }
    async prepare(ac,output){
        this.ac=ac;
        const master=this.master=ac.createGain();
        master.gain.value=0;
        const limiter=ac.createDynamicsCompressor();
        limiter.knee.value=14;limiter.ratio.value=5;limiter.threshold.value=-11;
        limiter.attack.value=.005;limiter.release.value=.167;
        master.connect(limiter);limiter.connect(output||ac.destination);
        if(!pcmForEngine.has(this.e))pcmForEngine.set(this.e,this.e.synthesize());
        let ptr=pcmForEngine.get(this.e);
        this.noise=[16,16,16,16,1,8,7].map((seconds,i)=>{
            const frames=seconds*24000;
            const b=ac.createBuffer(i===5?2:1,frames,24000);
            for(let channel=0;channel<b.numberOfChannels;channel++){
                const pcm=new Float32Array(this.e.memory.buffer,ptr,frames);
                b.copyToChannel(pcm,channel);
                ptr+=frames*4;
            }
            return b;
        });
        const source=(i,pan,level,cut,hp,pitch=1,body=0,stereo=false)=>{
            const filter=ac.createBiquadFilter(),high=ac.createBiquadFilter();
            const gain=ac.createGain(),panner=ac.createStereoPanner();
            filter.type='lowpass';filter.frequency.value=cut;filter.Q.value=-1.98;
            high.type='highpass';high.frequency.value=hp;high.Q.value=-2.14;
            panner.pan.value=pan;gain.gain.value=0;
            high.connect(filter);
            if(body){
                // Preserve some of the audible upper bass on small speakers.
                const peak=ac.createBiquadFilter();
                peak.type='peaking';peak.frequency.value=i===1?174:105;
                peak.Q.value=.744;peak.gain.value=body;
                filter.connect(peak);peak.connect(gain);
            }else filter.connect(gain);
            gain.connect(panner);
            let receiver=null;
            if(stereo){
                const pair=ac.createChannelSplitter(2),out=ac.createChannelMerger(2);
                panner.connect(pair);
                receiver=[0,1].map(channel=>{
                    const delay=ac.createDelay(.002);
                    pair.connect(delay,channel);delay.connect(out,0,channel);
                    return delay.delayTime;
                });
                out.connect(master);
            }else panner.connect(master);
            const voice={i,receiver,high,gain:gain.gain,freq:filter.frequency,level,pan:panner.pan,base:pan,pitch};
            this.voices.push(voice);
            return voice;
        };
        // The first two buffers contain the same source after two different
        // propagation lengths. The line of sight and the ground reflection
        // have a common phase. The two trench exits are partially incoherent.
        this.main=source(0,0,.944,7920,9,1,3.87,true);
        this.front=source(1,0,.89,8130,9.6,1,4.514,true);
        this.north=source(0,-.573,.722,5140,15,.935,4.14,true);
        this.south=source(1,.532,.668,4611,13,1.061,3.71,true);
        this.plume=source(1,.017,1.035,6800,9.5,1.021,3.69,true);
        this.floor=source(0,-.19,.42,2071,15);
        this.start=source(6,0,1,6116,12,1,3.34);
        this.wind=source(2,-.46,.226,970,52,.93);
        this.air=source(2,.78,.205,1560,61,1.061);
        this.hiss=source(3,.06,.138,5700,839,.97);
        this.crossing=()=>[
            source(0,0,1.17,9610,12,1,3.34,true),source(0,-.071,.98,7150,12,1,2.34,true),
            source(1,0,1.24,8950,9,1,3.76,true),source(1,.083,.94,6880,9,1,3.08,true)
        ];
        this.paths=new Float32Array(this.e.memory.buffer,this.e.soundPaths(),40);
        try{
            this.voice=await ac.decodeAudioData(decodeBinary(countdown).buffer);
        }catch(err){console.warn('Archival commentary could not be decoded.',err)}
    }
    buffer(index,reverse){
        const a=this.noise[index];
        if(!reverse)return a;
        if(!this.reversed[index]){
            const b=this.ac.createBuffer(a.numberOfChannels,a.length,a.sampleRate);
            for(let i=0;i<b.numberOfChannels;i++)b.copyToChannel(a.getChannelData(i).slice().reverse(),i);
            this.reversed[index]=b;
        }
        return this.reversed[index];
    }
    // Stop old paths with a short release. Disconnecting a node immediately
    // also erases earlier portions of an offline render.
    retire(v,clock){
        if(!v||!v.node)return;
        v.gate.setTargetAtTime(0,clock,.005);
        v.node.stop(clock+.043);
        v.node=null;
    }
    path(v,buffer,destination,loop,offset,pitch,clock,level=1){
        this.retire(v,clock);
        const ac=this.ac,node=ac.createBufferSource(),gain=ac.createGain();
        node.buffer=buffer;node.loop=loop;
        node.connect(gain);gain.connect(destination);
        gain.gain.setValueAtTime(0,clock);
        gain.gain.setTargetAtTime(level,clock,loop?.012:.001);
        node.playbackRate.setValueAtTime(pitch,clock);
        node.start(clock,offset);
        v.node=node;v.gate=gain.gain;
    }
    stopComms(clock=this.ac.currentTime){
        this.retire(this.announcement,clock);
        this.radio=null;
    }
    // Age is in mission seconds since the impulse reaches the observer.
    // Starting inside a receding spray curtain should only play its tail.
    transient(index,age,level,rate,clock,jump,scale=1){
        const v=this.effects[index]||(this.effects[index]={});
        const pitch=scale*Math.min(1.5,Math.max(.38,Math.pow(Math.abs(rate),.39)));
        const duration=this.noise[index].duration;
        const reverse=rate<0;
        const dt=age*pitch/Math.abs(rate);
        const offset=reverse?duration-dt:dt;
        if(level<.001||offset<0||offset>=duration||Math.abs(rate)>9){
            this.retire(v,clock);
            return;
        }
        if(!v.node||jump||Math.abs((clock-v.origin)*pitch-offset)>.147){
            // If a slow refresh misses the very front of the shock, keep
            // the attack. A seek into the decay retains its exact phase.
            const start=!v.node&&!jump&&offset<.105?0:offset;
            this.path(v,this.buffer(index,reverse),this.master,false,start,pitch,clock,level);
            v.origin=clock-start/pitch;
        }else v.gate.setTargetAtTime(level,clock,.026);
    }
    update(time,rate,play,state,force=false,clock=this.ac?.currentTime){
        const ac=this.ac;
        if(!ac||!this.main)return;
        const approach=(prop,value,lag=.055)=>prop.setTargetAtTime(value,clock,lag);
        const audible=play&&!this.muted&&this.volume>.001&&rate!==0;
        approach(this.master.gain,audible?this.volume:0,.014);
        if(!audible){
            this.stopComms(clock);
            for(const v of this.voices)this.retire(v,clock);
            for(const v of Object.values(this.effects))this.retire(v,clock);
            this.active=false;
            return;
        }
        const dist=state[11],alt=state[8],delta=time-this.lastTime;
        const close=1/(1+dist/1390),emission=state[10];
        const jump=force||!this.active||rate!==this.lastRate||Math.abs(delta/rate)>.45;
        const speed=Math.min(1.4,Math.max(.415,Math.pow(Math.abs(rate),.245)));
        const cap=x=>Math.max(0,Math.min(1,x));
        const transmission=cap((73000-alt)/54000);
        this.e.soundPaths();
        const field=this.paths,ordinary=1-field[16];
        const mix=state[12]*transmission*ordinary;
        const drive=Math.max(.015,state[15]);
        const deflection=cap((emission+.32)/4.21)*cap((12.6-emission)/6.3);
        const airborne=cap((emission-2.1)/11.97);
        const roar=mix*(1.091+.343*deflection+.022*airborne)*Math.pow(drive,-.32);
        const vent=state[14]*cap((-emission+3)/7);
        const bearing=Math.max(-1,Math.min(1,state[35]));
        const doppler=(now,prev)=>jump||Math.abs(delta)<.0001||prev===undefined?
            1:Math.min(1.84,Math.max(.48,(now-prev)/delta));
        // A moving observer changes both the arrival rate and spectrum.
        // Use each path's own retarded time to stay on the right side of
        // the shock, including when running backward through ignition.
        const layer=(v,amp,hz,at,pan,offset=0,signedRate)=>{
            const ratio=signedRate===undefined?doppler(at,v.previous):
                Math.max(.29,Math.min(2.4,Math.abs(signedRate)));
            v.previous=at;
            if(amp<.000005){
                if(v.node)this.retire(v,clock);
                v.previous=undefined;
                return;
            }
            const pitch=Math.min(2.4,v.pitch*ratio*speed);
            if(jump||!v.node){
                const raw=at*v.pitch+offset,phase=raw-16*Math.floor(raw/16);
                const reverse=(rate<0)!==(signedRate<0);
                this.path(v,this.buffer(v.i,reverse),v.high,true,reverse?(16-phase)%16:phase,pitch,clock);
                v.freq.setValueAtTime(hz,clock);
            }
            approach(v.gain,amp*v.level,jump?.012:.032);
            approach(v.freq,hz,jump?.009:.092);
            const axis=v.base+pan*(1-Math.abs(v.base))*.822;
            approach(v.pan,axis,jump?.014:.044);
            if(v.receiver){
                // A compact stereo pair on the camera, 18 cm apart.
                // The capsule facing the source receives the front first.
                const spacing=.18/(343-44*cap(alt/14000));
                approach(v.receiver[0],spacing*Math.max(0,axis),jump?.014:.044);
                approach(v.receiver[1],spacing*Math.max(0,-axis),jump?.014:.044);
            }
            approach(v.node.playbackRate,pitch,.073);
        };
        // Broad absorption curve. The near engines are bright, the distant
        // boom carries through the humid boundary layer long after the hiss.
        const airCut=(hz,r)=>167+hz/Math.pow(1+Math.max(r,0)/1740,1.24);
        const far=cap((dist-113)/1724);
        const blade=.131+.488*far+.254*airborne;
        layer(this.main,roar*(1-blade),airCut(10700+1904*deflection,dist),emission,bearing);
        layer(this.front,roar*blade,airCut(12032,dist),emission,bearing);
        const trace=(v,k,cut,offset)=>layer(v,field[k+2]*transmission*ordinary,
            airCut(cut,field[k+1]),field[k],field[k+3],offset);
        trace(this.north,0,4350,4.186);
        trace(this.south,4,4320,9.516);
        trace(this.plume,8,8908,1.739);
        trace(this.floor,12,2191,0);
        if(field[16]>0||this.passVoices){
            const voices=this.passVoices||(this.passVoices=this.crossing());
            for(let j=0;j<4;j++){
                const k=20+5*j;
                layer(voices[j],field[k+2]*transmission,airCut(8890,field[k+1]),
                      field[k],field[k+3],j>=2?1.739:0,field[k+4]);
            }
        }
        const wake=field[18]*transmission;
        layer(this.wind,state[13]+.083*mix+2.83*wake,970+1830*wake,time,0,2.14);
        layer(this.air,state[13]+2.46*wake,1560+2570*wake,time,0,4.39);
        layer(this.hiss,vent*(.007+.132*close)+state[13]*.058,5700,emission,bearing,1.171);
        const start=this.start,age=emission+6.4,duration=this.noise[6].duration;
        if(age>=0&&age<duration&&Math.abs(rate)<=5&&state[14]>.001){
            const offset=rate<0?duration-age:age;
            const pitch=Math.max(.1,Math.min(5,Math.abs(rate)*doppler(emission,this.lastEmission)));
            const cursor=start.cursor+(clock-start.clock)*start.pitch;
            if(jump||!start.node||Math.abs(offset-cursor)>.071){
                this.path(start,this.buffer(6,rate<0),start.high,false,offset,pitch,clock);
                start.cursor=offset;
            }else{
                start.node.playbackRate.setTargetAtTime(pitch,clock,.026);
                start.cursor=cursor;
            }
            start.clock=clock;start.pitch=pitch;
            approach(start.gain,.85*state[14]/(1+Math.pow(dist/1284,.87)),.019);
            approach(start.freq,airCut(3708,dist),.042);
            approach(start.pan,.817*bearing,.023);
        }else this.retire(start,clock);
        this.transient(4,state[36],1.02*state[37],rate,clock,jump,field[17]||1);
        this.transient(5,state[38],.84*state[39],rate,clock,jump);
        const position=time+8.54;
        if(this.voice&&this.comms&&position>=0&&position<this.voice.duration&&Math.abs(rate-1)<.001){
            const err=this.radio?Math.abs(position-(clock-this.started)):100;
            if(err>.137||!this.radio){
                this.stopComms(clock);
                this.announcement={};
                this.path(this.announcement,this.voice,this.master,false,position,1,clock,.874);
                this.radio=this.announcement.node;
                this.started=clock-position;
            }
        }else this.stopComms(clock);
        this.lastTime=time;this.lastRate=rate;this.lastEmission=emission;this.active=true;
    }
}
