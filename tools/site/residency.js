// A time step needs exactly two consecutive records per participating
// solver. Share immutable slots with the GPU decoders. Attach data only
// for the blocks containing those records or just ahead of the playhead.
const missionAir={
    cryogenic:{label:'Pad vapor',start:-60,end:8,active:t=>t<8},
    deluge:{label:'Launch cloud',start:-6.5,end:76,active:t=>t>=-6.5&&t<=76},
    lightoff:{label:'Engine start',start:-4,end:-1.5,active:t=>t>-4&&t<-1.5}
};
const airBlocks=new Map();
for(const [series,group] of Object.entries(missionAir)){
    const entries=Object.entries(manifest).filter(([,o])=>o.series===series)
        .sort((a,b)=>a[1].keys[0]-b[1].keys[0]);
    const list=group.list=[];
    for(const [i,[key,info]] of entries.entries()){
        const first=list.length;
        // Adjacent blocks overlap for exactly one interpolation interval.
        // The first record of B must be ready on the last tick in A.
        const start=i?list[first-1].time:group.start;
        const until=entries[i+1]?.[1].keys[0]??Infinity;
        const end=Math.min(group.end,until);
        const present=t=>group.active(t)&&(!i||t>=start)&&t<until;
        const block={key,group,info,first,start,end,present};
        for(const time of info.keys)list.push({time,bytes:null});
        airBlocks.set(key,block);
    }
    if(list.length<2)throw Error('Missing '+group.label+' sequence');
}
/*MAPS*/
const initialTime=()=>filmIndex===null?-20:filmClock.view(filmIndex)[0];
function requiredAtOpen(key,restore){
    if(airBlocks.has(key))return !restore&&airBlocks.get(key).present(initialTime());
    return !restore||!['binary','countdown'].includes(key);
}
async function unpackBlock(block,signal){
    if(block.gpu)return unpackTexture(block,signal);
    const table=await unpackSeries(block.key);
    if(signal?.aborted)return;
    const {first,group,info}=block;
    if(table.length!==info.keys.length||table.some((r,i)=>r.time!==info.keys[i]))
        throw Error('Invalid '+group.label+' recording');
    table.forEach((row,i)=>{group.list[first+i].bytes=row.bytes});
    block.ready=table[0].bytes.buffer.byteLength;
}
async function prepareInitialAir(){
    await Promise.all([...airBlocks.values()].filter(b=>byteBank.has(b.key)&&b.present(initialTime())&&!b.job)
        .map(block=>unpackBlock(block)));
}
function warm(block){
    const {key,info}=block;
    if(block.job||block.ready||block.error||(!block.decode&&byteBank.has(key)))return;
    const control=block.job=new AbortController();
    const {signal}=control;
    if(!byteBank.has(key))block.received=0;
    const update=(_,size)=>{if(block.job===control)block.received=size};
    (async()=>{
        try{
            if(!byteBank.has(key))await getFile(key,info,signal,update);
            if(!signal.aborted&&block.decode)await unpackBlock(block,signal);
        }catch(err){
            if(!signal.aborted)block.error=err;
        }finally{
            if(block.job===control)block.job=null;
        }
    })();
}
function discard(block){
    if(block.onDevice)return;
    block.job?.abort();
    block.job=null;block.error=null;block.received=0;
    byteBank.delete(block.key);
    if(block.gpu){block.content=null;block.ready=0;return}
    if(block.ready){
        const {first,group,info}=block;
        for(let j=0;j<info.keys.length;j++)group.list[first+j].bytes=null;
        block.ready=0;
    }
}
function enableFieldRetry(player){
    const retry=()=>{
        for(const block of airBlocks.values())if(block.error)discard(block);
        if(player.awaitingAir)player.needsRender=true;
    };
    $('fieldRetry').onclick=retry;
    window.addEventListener('online',retry);
}
function enoughAir(player){
    const t=player.time;
    // A long shutter can straddle the last interval in a block. Keep the
    // two surrounding records for every time the camera can sample. Each
    // stream's blocks are wider than the longest exposure (1/48 s).
    const half=shutterWindow(player);
    const step=player.playing&&!player.scrubbing?player.direction*Math.min(6,Math.max(.25,player.rate)):0;
    // After a jump, 81 engine-start samples can be due in just 2.5 s.
    // Hold once for the remaining compressed files before ignition.
    // The usual short decode window keeps expanded memory bounded.
    const ignition=missionAir.lightoff;
    const buffer=step>0&&step<=1&&!player.directed&&t>=ignition.start-.25&&t<ignition.end;
    let missing='',failed='',bytes=0,size=0,jobs=0;
    const incoming=[];
    for(const block of airBlocks.values()){
        const active=block.present(t)||half>0&&(block.present(t-half)||block.present(t+half));
        if(block.gpu){
            const windows=block.group.windows;
            const span=windows.find(([,end])=>end>=t)||windows.at(-1);
            [block.start,block.end]=span;
            if(step<0&&t<span[0])[block.start,block.end]=windows.findLast(([a])=>a<=t)||span;
        }
        const gap=step>0?block.start-t:step<0?t-block.end:Infinity;
        // Buffer compressed data during the count. Start expanding it
        // shortly before use, at most a few time keys ahead at ignition.
        const soon=gap>=0&&gap<=Math.abs(step)*(step>0?20:13);
        block.decode=active||soon&&gap<=(block.gpu ? .63 : Math.min(.42,.20*Math.abs(step)));
        const ahead=buffer&&block.group===ignition&&(active||soon);
        if(ahead||active&&!block.ready){
            // An in-progress decode has already taken its input out of
            // byteBank. Only the current sample needs to finish decoding.
            const fetched=block.ready||byteBank.has(block.key)||
                block.job&&block.received===block.info.bytes;
            if(active&&!block.ready||!fetched){
                if(block.error&&!failed)failed=block.group.label;
                if(!missing)missing=block.group.label;
            }
            size+=block.info.bytes;
            bytes+=fetched?block.info.bytes:block.received||0;
        }
        if(active&&!block.ready){
            warm(block);
        }else if(soon&&!block.ready){
            if(block.decode&&byteBank.has(block.key))warm(block);
            if(!byteBank.has(block.key)&&!block.job&&!block.error)incoming.push({block,gap});
        }else if(!active&&!soon){
            // Keep a small guard interval to avoid re-fetching a block
            // when a finger is resting on a time boundary.
            const guard=block.ready ? .19 : (!step?2.5:.31);
            if(t<block.start-guard||t>block.end+guard)discard(block);
        }
        if(block.job)jobs++;
    }
    if(incoming.length&&jobs<3){
        incoming.sort((a,b)=>a.gap-b.gap);
        for(const {block} of incoming.slice(0,3-jobs))warm(block);
    }
    const badge=$('fieldLoad');
    if(missing){
        const fraction=Math.floor(100*bytes/size);
        const label=$('fieldLabel'),retry=$('fieldRetry'),target=$('fieldTarget');
        const met=formatTime(t,2);
        if(target.textContent!==met)target.textContent=met;
        const text=failed?failed+' unavailable':fraction<100?missing+'  '+fraction+'%':'Preparing '+missing.toLowerCase();
        if(label.textContent!==text)label.textContent=text;
        retry.hidden=!failed;
        badge.hidden=false;
        if(!player.awaitingAir){
            player.awaitingAir=true;player.cancelStill();
            player.syncSound(true);
        }
        player.t0=performance.now();
        player.needsRender=true;
        player.updateTimeline();
        return false;
    }
    if(player.awaitingAir){
        player.awaitingAir=false;
        badge.hidden=true;
        player.t0=performance.now();
        player.forceAudio=true;
    }
    return true;
}

class ActiveVolumes{
    constructor(device){
        this.d=device;
        const d=device,e=d.e,g=d.g;
        const capacity=new Int32Array(d.memory,e.sliceShape(),4)[3];
        const input=new Uint8Array(d.memory,e.sliceBuffer(),capacity);
        this.blank=g.createTexture();
        d.bind('startA',this.blank,g.TEXTURE_3D);
        g.texImage3D(g.TEXTURE_3D,0,g.RGBA8,1,1,1,0,g.RGBA,g.UNSIGNED_BYTE,new Uint8Array(4));
        d.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
        this.idle={
            input,slots:[],list:null,
            sample(){d.frame.fill(0,180,196)},
            bind:()=>{
                d.bind('startA',this.blank,g.TEXTURE_3D);
                d.bind('startB',this.blank,g.TEXTURE_3D);
            }
        };
        this.flightMaps=new FlightMaps(d,this.blank);
        if(d.mobile)d.padAhead=new PadAhead(new Int32Array(d.memory,e.sliceShape(),4));
        d.fluid=d.vents=d.startup=this.idle;
        this.fallback();
        this.idle.bind();
    }
    storage(){
        let decoded=0,compressed=0;
        for(const b of airBlocks.values()){
            if(!b.onDevice)decoded+=b.ready||0;
            compressed+=byteBank.get(b.key)?.byteLength||0;
        }
        return {decoded,compressed};
    }
    fallback(){
        // An inactive sampler still requires a complete texture on WebGL.
        for(const id of ['smokeField','smokeNext','windA','windB','hotA','hotB','shadeSteamB'])
            this.d.bind(id,this.blank,this.d.g.TEXTURE_3D);
    }
    current(t){
        const d=this.d,g=d.g,air=missionAir,idle=this.idle;
        this.flightMaps.current(t);
        d.padAhead?.plan(air.deluge.list,t,d.ctrl[19]);
        if(air.deluge.active(t)){
            if(d.fluid===idle)d.fluid=new FlowCache(d,air.deluge.list);
        }else if(d.fluid!==idle&&(t<-7||t>76.5)){
            for(const s of d.fluid.slots){
                g.deleteTexture(s.density);g.deleteTexture(s.velocity);g.deleteTexture(s.products);
            }
            d.fluid=idle;
            this.fallback();
        }
        if(air.cryogenic.active(t)){
            if(d.vents===idle)d.vents=new VentCache(d,air.cryogenic.list);
        }else if(d.vents!==idle&&t>8.4){
            for(const s of d.vents.slots)g.deleteTexture(s.tex);
            d.vents=idle;
        }
        if(air.lightoff.active(t)){
            if(d.startup===idle)d.startup=new StartCache(d,air.lightoff.list);
        }else if(d.startup!==idle&&(t<-4.3||t>-1.2)){
            for(const s of d.startup.slots)g.deleteTexture(s.tex);
            d.startup=idle;
            this.idle.bind();
        }
    }
}
