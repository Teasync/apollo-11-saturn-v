// Hosted player bootstrap. Only the mobile or desktop set of map levels
// is requested. Each object has a content-addressed name and a byte count.
const portable=matchMedia('(pointer:coarse)').matches&&navigator.maxTouchPoints>0;
const files=/*NETWORK*/;
const manifest={...files.shared,...(portable?files.touch:files.desktop)};
const byteBank=new Map(),assets={};
const readFrame=()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
function decodeBinary(key){
    const bytes=byteBank.get(key);
    if(!bytes)throw Error('Missing data for '+key);
    // Web Audio may take ownership of its input buffer.
    if(key==='countdown')return bytes.slice();
    byteBank.delete(key);
    return bytes;
}
function updateLoad(label,value,detail){
    const status=$('loading');
    status.hidden=false;
    $('loadStatus').textContent=label;
    $('loadSize').textContent=detail;
    $('loadTrack').value=value;
    $('percentage').textContent=Math.floor(value*100)+'%';
}
/*TRANSFER*/
async function unpackFixed(bytes,file){
    const stream=new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    const src=new Uint8Array(await new Response(stream).arrayBuffer());
    if(src.length!==file.unpacked)throw Error('Unexpected size for '+file.url);
    if(file.packing==='gzip')return src;
    if(file.packing!=='rgba-delta'||src.length%4)throw Error('Unexpected texture format');
    const rgba=new Uint8Array(src.length);
    let i=0;
    for(let channel=0;channel<4;channel++){
        let value=0;
        for(let j=channel;j<rgba.length;j+=4)rgba[j]=value=(value+src[i++])&255;
    }
    return rgba;
}
async function getFile(key,file,signal,update){
    try{
        const data=await checkedFetch(file.url,file,signal,at=>update(key,at));
        const bytes=file.packing?await unpackFixed(data,file):data;
        if(signal.aborted)throw signal.reason;
        byteBank.set(key,bytes);
    }catch(error){
        if(signal.aborted)throw signal.reason;
        console.warn('Failed to retrieve',key,error);
        throw Error('A flight file did not load. Check your connection and try again.');
    }
}
async function provision(restore=false){
    if(typeof WebAssembly==='undefined'||!window.WebGL2RenderingContext||!window.DecompressionStream)
        throw Error('Open the simulation in an up-to-date browser with WebGL 2.');
    const request=new AbortController();
    const entries=Object.entries(manifest).filter(([key])=>requiredAtOpen(key,restore));
    const total=entries.reduce((sum,[key,x])=>sum+x.bytes,0);
    const read=Object.create(null);
    let bytes=0,displayed=-1000;
    const refresh=(key,n)=>{
        const old=read[key]||0;
        if(n>old){bytes+=n-old;read[key]=n}
        const stamp=performance.now();
        if(stamp-displayed<75&&bytes<total)return;
        displayed=stamp;
        const display=n=>(n/1e6).toFixed(1);
        updateLoad(restore?'Restoring graphics':'Loading flight',.87*bytes/total,display(bytes)+' / '+display(total)+' MB');
    };
    refresh('',0);
    entries.sort((a,b)=>b[1].bytes-a[1].bytes);
    let i=0;
    async function lane(){
        while(i<entries.length){
            const [key,file]=entries[i++];
            await getFile(key,file,request.signal,refresh);
        }
    }
    try{
        await Promise.all(Array.from({length:4},lane));
    }catch(e){request.abort();throw e}
    updateLoad('Preparing the launch pad',.89,'LC-39A');
    await readFrame();
    for(const [key,file] of entries)if(file.mime){
        assets[key]=URL.createObjectURL(new Blob([decodeBinary(key)],{type:file.mime}));
    }
    /*INFLATE*/
    await prepareInitialAir();
}
async function textures(device){
    // Decode map levels one at a time, yielding their memory after upload.
    for(const [key,url] of Object.entries(assets)){
        const img=new Image();
        img.decoding='async';img.src=url;
        await img.decode();
        const name=key==='surfaces'?'surfaceMap':key+'Map';
        const factor=device.limit/Math.max(img.width,img.height);
        if(factor<1){
            const scaled=await createImageBitmap(img,{resizeWidth:Math.round(img.width*factor),
                resizeHeight:Math.round(img.height*factor),resizeQuality:'high',colorSpaceConversion:'none'});
            device.image(name,scaled);scaled.close();
        }else device.image(name,img);
        img.removeAttribute('src');
        URL.revokeObjectURL(url);
        delete assets[key];
    }
}
function releaseTables(){
    /*RELEASE*/
}
function showFailure(error){
    console.error(error);
    const box=$('loading');
    box.hidden=false;
    $('hud').inert=true;
    $('loadPhase').hidden=true;
    $('problem').hidden=false;
    $('reason').textContent=String(error.message||error).slice(0,280);
    $('retry').onclick=()=>location.reload();
    $('retry').focus();
}
async function enter(){
    await provision();
    await start();
}

