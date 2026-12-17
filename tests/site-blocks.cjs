// Test the actual packaged data and residency code without a GPU.
// Walk both sides of every interpolation boundary, reverse in mid-load,
// and verify that the view has the exact bytes from the original solver.
const assert=require('node:assert/strict'),fs=require('node:fs');
const path=require('node:path'),gzip=require('node:zlib'),hash=require('node:crypto').hash;
const root=path.resolve(process.argv[2]||'sites/apollo-11/dist');
const script=fs.readFileSync(path.join(root,'player.js'),'utf8');
function section(begin,end){
    const start=script.indexOf(begin),stop=script.indexOf(end,start);
    assert(start>0&&stop>start);
    return script.slice(start,stop);
}
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const source={cryogenic:'vents',lightoff:'start',deluge:'pad'};
const requests=new Set();
async function fetchLocal(key,{signal}){
    const file=path.join(root,key);
    assert(file.startsWith(path.join(root,'flight')+path.sep));
    requests.add(key);
    await pause(1+(key.charCodeAt(12)%5));
    if(signal.aborted)throw signal.reason;
    return new Response(fs.readFileSync(file));
}
const air=new Function('fetch','crypto',
    'const portable=true,filmIndex=null,formatTime=String,badge={},$=id=>id==="fieldLoad"?badge:{};\n'+
    'const minTime=-60,endTime=15543;\n'+
    section('const shutterStops=','class FlightPlayer{')+
    section('const files={','async function provision(')+
    section('async function inflate(','class FlowCache{')+
    section('const missionAir={','function reportFailure(')+
    'return {shutterWindow,enoughAir,missionAir,airBlocks,manifest,requiredAtOpen,badge,byteBank,FlightMaps,getFile,storage:ActiveVolumes.prototype.storage};'
)(fetchLocal,globalThis.crypto);

const blank={},tex={};
const atmosphere=gzip.gunzipSync(fs.readFileSync(path.join(__dirname,'../assets/clouds.gz')));
const uploaded=new Set();
function checkLayer(name,offset,{w,h,d,out}){
    const wind=name==='stormMap';
    assert.deepEqual([w,h,d],wind?[720,361,1]:[1440,721,2]);
    const base=(wind?1440*721*6*4:0)+w*h*4*offset;
    for(let z=0;z<d;z++)for(let j=0;j<4;j++){
        let c=0;
        for(let i=0;i<w*h;i++){
            const datum=atmosphere[base+(4*z+j)*w*h+i];
            c=wind&&i%w?(c+datum)&255:datum;
            if(out[(z*w*h+i)*4+j]!==c)throw Error('Changed weather layer '+name+' '+offset);
        }
    }
    const key=name+offset;
    assert(!uploaded.has(key));
    uploaded.add(key);
}
const maps=new air.FlightMaps({
    tex,g:{deleteTexture(){}},bind(){},volume(k){tex[k]={}},
    installWeather(name,layers){
        for(const [offset,layer] of layers)checkLayer(name,offset,layer);
    },
    installExhaust(flow,annulus,shear){
        assert.equal(flow.byteLength,192*96*16*4);
        assert.equal(annulus.byteLength,192*96*112*4);
        assert.equal(shear.byteLength,240*240*180*2);
        tex.jetMap={};tex.shearMap={};
    },
    installCondensation(parcel){
        assert.equal(parcel.byteLength,96*360*113*4);
        tex.sonicMap={};
    }
},blank);
const points=new Set([-60,-38,-20,-6.5,-4,-2.56,-1.5,0,4,8,9,19,55.99,56,56.01,76,84,84.01,89,135,162.87,163.2,699.3,702,704,1679,1680,1680.001,6359,6360,6361,8879,8880,8880.01,8881,9856.2,9856.33,10205,10206,10207,15543]);
let n=0;
for(const [series,stem] of Object.entries(source)){
    const original=gzip.gunzipSync(fs.readFileSync(path.join(__dirname,'../assets',stem+'.gz')));
    const group=air.missionAir[series];
    const all=[];
    let cursor=0;
    for(const b of air.airBlocks.values()){
        if(b.group!==group)continue;
        const bytes=fs.readFileSync(path.join(root,b.info.url));
        assert.equal(bytes.byteLength,b.info.bytes);
        assert.equal(hash('sha256',bytes),b.info.hash);
        all.push(gzip.gunzipSync(bytes));
    }
    const delivered=Buffer.concat(all);
    const baked=series==='lightoff'&&delivered[8]===255;
    if(!baked)assert(delivered.equals(original));
    const engine=baked?require('../tools/site/ignition.cjs').engine(
        gzip.gunzipSync(fs.readFileSync(path.join(root,air.manifest.binary.url)))):null;
    let out=0;
    for(const row of group.list){
        const time=original.readFloatLE(cursor),length=original.readUInt32LE(cursor+4);
        assert.equal(row.time,time);
        points.add(time);points.add(time-.000000001);points.add(time+.000000001);
        assert.equal(delivered.readFloatLE(out),time);
        const bytes=delivered.readUInt32LE(out+4);
        row.expected=delivered.subarray(out+8,out+8+bytes);
        if(engine){
            const recording=original.subarray(cursor+8,cursor+8+length);
            assert(recording.equals(row.expected.subarray(8,length+8)));
            const volume=Buffer.from(engine.unpack(recording)),lights=Buffer.from(engine.light);
            assert(volume.equals(engine.unpack(row.expected)),'Light field at '+time);
            assert(lights.equals(engine.light),'Reflections at '+time);
        }
        out+=8+bytes;
        cursor+=8+length;
        n++;
    }
    if(engine)console.log('Identical 3D light and reflection inputs for all',group.list.length,'ignition keys');
    assert.equal(out,delivered.length);
    assert.equal(cursor,original.length);
}
console.log('Identical',n,'time keys,',air.airBlocks.size,'blocks');
const p={gpu:{hdr:true,linear:true},quality:'high',shutter:0,playing:false,rate:1,direction:1,cancelStill(){},syncSound(){},updateTimeline(){}};
const stats={decoded:0,compressed:0,working:0,steps:0};
async function seek(t){
    p.time=t;
    const start=performance.now();
    while(!air.enoughAir(p)){
        assert(p.awaitingAir&&!air.badge.hidden&&performance.now()-start<30000,'Load stalled at '+t);
        await pause(1);
    }
    assert(!p.awaitingAir);
    checkView(t);
    const half=air.shutterWindow(p);
    if(half){
        for(let i=0;i<48;i++)checkView(t+((i+.5)/24-1)*half);
        stats.shutter=(stats.shutter||0)+48;
    }
    const {decoded,compressed}=air.storage();
    stats.decoded=Math.max(stats.decoded,decoded);
    stats.compressed=Math.max(stats.compressed,compressed);
    stats.working=Math.max(stats.working,decoded+compressed);
    stats.steps++;
}
function checkView(t){
    maps.current(t);
    const layers=t<1680?[0]:t<8880?[0,2]:[2,4];
    for(const i of layers)assert(uploaded.has('cloudMap'+i));
    assert(uploaded.has('stormMap0'));
    if(t>=6360)assert(uploaded.has('stormMap1'));
    if(t>=-3.36&&t<=701.71||t>=9856.2&&t<=10205.41)assert(tex.jetMap!==blank&&tex.shearMap!==blank);
    if(t>=56&&t<=84)assert(tex.sonicMap!==blank);
    if(t>=89&&t<=162.87)assert(tex.carrierMap!==blank);
    for(const [key,g] of Object.entries(air.missionAir)){
        if(!g.active(t))continue;
        const list=g.list;
        let i=0;
        if(key==='lightoff'||key==='cryogenic'){
            const sampling=key==='lightoff'?32:8;
            i=Math.max(0,Math.min(list.length-2,Math.floor((t-list[0].time)*sampling)));
        }else{
            while(i+2<list.length&&list[i+1].time<=t)i++;
        }
        for(const row of [list[i],list[i+1]]){
            if(!row.bytes)throw Error('Absent data for '+key+' at '+t+' key '+row.time);
            if(!row.compared){
                assert(row.expected.equals(row.bytes),'Changed source data at '+t);
                // Record a boolean on the stable slot, never keep its array alive.
                row.compared=true;
            }
        }
    }
}
async function test(){
    const start=Object.entries(air.manifest).filter(([key])=>air.requiredAtOpen(key,false));
    console.log('Boot',start.length,'files,',start.reduce((a,[,v])=>a+v.bytes,0),'bytes');
    const paths={binary:'engine.wasm',eddies:'assets/eddies.vol',insulation:'assets/insulation.vol',
        atmosphereLut:'assets/atmosphere.vol'};
    for(const [key,name] of Object.entries(paths)){
        const file=air.manifest[key];
        assert(file.packing);
        await air.getFile(key,file,new AbortController().signal,()=>{});
        const original=fs.readFileSync(path.resolve(__dirname,'..',name));
        assert(original.equals(air.byteBank.get(key)),'Invalid byte reconstruction for '+key);
        air.byteBank.delete(key);
    }
    console.log('Verified Wasm and three RGBA volumes');
    await seek(-20);
    assert.deepEqual([...uploaded].sort(),['cloudMap0','stormMap0']);
    const sorted=[...points].sort((a,b)=>a-b);
    for(const t of sorted)await seek(t);
    for(const [key,g] of Object.entries(air.missionAir))assert(g.list.every(row=>row.compared),'Untested keys in '+key);
    p.playing=true;p.direction=-1;
    for(const t of sorted.reverse())await seek(t);
    p.direction=1;
    for(let j=0;j<550;j++){
        if(!(j%12))await pause(2);
        await seek(-21+j/15);
    }
    for(const t of [-20,6,-2.26,1,-3.07,18,-45,-1.53,6,0,-4.041,16.86]){
        p.time=t;air.enoughAir(p);
    }
    await seek(15482.26);await pause(25);
    assert.equal(air.storage().decoded,0);
    assert.equal(air.storage().compressed,0);
    for(const t of [-1.97,-2.11,5.25,83.1,-60,-2.73])await seek(t);
    p.playing=false;p.shutter=48;
    const dates=new Set([56,84,-6.5,-4,-1.5,8,76,88,164,702,1679,6359,8879,8881,9856,10206]);
    for(const b of air.airBlocks.values()){
        if(b.gpu)continue;
        assert(b.end-b.start>1/48);
        dates.add(b.start);dates.add(b.end);
    }
    for(const shift of [-.004,.004,0])for(const date of [...dates].sort((a,b)=>a-b)){
        const t=date+shift;
        if(t<=-60||t>=15543)continue;
        await seek(t);
    }
    assert(stats.shutter>5000);
    assert.equal(uploaded.size,5);
    console.log('Verified all',atmosphere.length,'bytes in',uploaded.size,'weather uploads');
    console.log('Peak bytes',stats);
    assert(stats.working<52000000);
}
test().catch(e=>{console.error(e);process.exitCode=1});

