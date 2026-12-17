function decodeBinary(str){
    if(Uint8Array.fromBase64)return Uint8Array.fromBase64(str);
    const s=atob(str),a=new Uint8Array(s.length);
    for(let i=0;i<a.length;i++)a[i]=s.charCodeAt(i);
    return a;
}
// Only the bracketing pair of 3D volumes occupies GPU memory. The compressed
// offline run is embedded with the engine. Even a random seek after a reverse
// pass needs at most two slice decodes.
async function inflate(archive){
    const stream=new Blob([decodeBinary(archive)]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Response(stream).arrayBuffer();
}
const sonicField=inflate(expansion);
const turbulentShear=inflate(mixing);
const exhaustFlow=inflate(chambers);
function decodeAnnulus(bytes){
    const a=new Uint8Array(bytes),plane=192*96,size=plane*112;
    if(a.length!==4*size)throw Error('Unexpected film transport data');
    const values=new Uint8Array(a.length);
    for(let c=0;c<4;c++)for(let k=0;k<size;k+=plane){
        const src=c*size+k;
        for(let j=0;j<plane;j++){
            const i=4*(k+j)+c;
            values[i]=a[src+j]+(j>=192?values[i-768]:0);
        }
    }
    return values;
}
const annulus=inflate(outerLayer).then(decodeAnnulus);
const shorelines=inflate(drainage);
function cloudTiles(data){
    // The three pressure integrals use paired maps, two RGBA layers per hour.
    // Wind is vector data at half the angular resolution, differenced in x.
    const src=new Uint8Array(data);
    let base=0;
    function unpack(w,h,d,delta){
        const n=w*h,out=new Uint8Array(4*d*n);
        for(let z=0;z<d;z++){
            for(let c=0;c<4;c++){
                for(let i=0,j=4*z*n+c;i<n;i++,j+=4)
                    out[j]=src[base+i]+(delta&&i%w?out[j-4]:0);
                base+=n;
            }
        }
        return {w,h,d,out};
    }
    const result=[unpack(1440,721,6,false),unpack(720,361,2,true)];
    if(base!==src.length)throw Error('Invalid cloud or wind layer');
    return result;
}
const weatherMaps=inflate(weatherData).then(cloudTiles);
async function unpackSeries(archive){
    const bytes=await inflate(archive);
    const table=new DataView(bytes);
    const list=[];
    for(let i=0;i<bytes.byteLength;){
        const time=table.getFloat32(i,true),n=table.getUint32(i+4,true);
        list.push({time,bytes:new Uint8Array(bytes,i+8,n)});
        i+=8+n;
    }
    return list;
}
const startSequence=unpackSeries(lightoff);
const padSequence=unpackSeries(deluge);
const ventSequence=unpackSeries(cryogenic);
class FlowCache{
    constructor(device,list){
        this.device=device;
        this.list=list;
        const g=device.g,e=device.e;
        const [x,y,z,capacity]=new Int32Array(device.memory,e.sliceShape(),4);
        this.dims=[x,y,z];this.half=[x/2,y/2,z/2];
        this.total=x*y*z;
        this.dryBytes=y*z*((x>255?2:1)+.25);
        this.input=new Uint8Array(device.memory,e.sliceBuffer(),capacity);
        this.flow=new Uint8Array(device.memory,e.sliceMotion(),this.total/2);
        this.products=new Uint8Array(device.memory,e.sliceProducts(),this.total/8);
        this.box=new Float32Array(device.memory,e.sliceBounds(),8);
        const make=(name,[w,h,d],format=g.RGBA8)=>{
            const a=g.createTexture();
            device.bind(name,a,g.TEXTURE_3D);
            g.texStorage3D(g.TEXTURE_3D,1,format,w,h,d);
            device.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
            return a;
        };
        this.support=new Uint8Array(device.memory,e.sliceSupport(),16*8*21);
        this.combined=new Uint32Array(4*21);
        this.slots=[0,1].map(()=>({
            support:new Uint8Array(this.support.length),
            density:make('smokeField',this.dims),
            velocity:make('windA',this.half),
            products:make('hotA',this.half,g.R8),
            bounds:new Float32Array(8),source:null
        }));
        // WebGL requires complete textures even when a shader branch is off.
        device.bind('smokeNext',this.slots[1].density,g.TEXTURE_3D);
        device.bind('windB',this.slots[1].velocity,g.TEXTURE_3D);
        device.bind('shadeSteamB',this.slots[1].density,g.TEXTURE_3D);
        device.bind('hotB',this.slots[1].products,g.TEXTURE_3D);
    }
    load(texture,wind,gas,slot,source){
        const gpu=this.device,g=gpu.g;
        gpu.bind(gas,slot.products,g.TEXTURE_3D);
        gpu.bind(wind,slot.velocity,g.TEXTURE_3D);
        const dry=source.bytes?.byteLength===this.dryBytes;
        if(source!==slot.source&&slot.dry&&dry){
            gpu.e.dryBounds(source.time);
            slot.bounds.set(this.box);
            slot.source=source;
        }
        if(source!==slot.source){
            const ahead=dry?null:gpu.padAhead?.take(source.time);
            let density=ahead?.density;
            if(!ahead){
                this.input.set(source.bytes);
                const ptr=gpu.e.unpackSmoke(source.bytes.length,source.time);
                density=new Uint8Array(gpu.memory,ptr,this.total*4);
            }
            slot.support.set(ahead?.support??this.support);
            // Update the union of the old and new dirty boxes. This clears
            // every previous texel even after a backwards jump. Sunlight
            // crosses to the western edge, so always include x = 0.
            const [w,h,d]=this.dims,old=slot.bounds,b=ahead?.bounds??this.box;
            const margin=Math.max(old[3],b[3]);
            const side=w/2+Math.max(old[7],b[7]);
            const right=slot.source?Math.min(w,Math.ceil(Math.max(side,old[4],b[4])/8)*8):w;
            const top=slot.source?Math.min(h,Math.ceil(Math.max(margin,old[5],b[5])/2)*2):h;
            const back=slot.source?Math.max(0,Math.floor(Math.min(d/2-margin,old[2],b[2])/2)*2):0;
            const front=slot.source?Math.min(d,Math.ceil(Math.max(d/2+margin,old[6],b[6])/2)*2):d;
            const size=front-back;
            slot.bounds.set(b);
            g.pixelStorei(g.UNPACK_ROW_LENGTH,w/2);
            g.pixelStorei(g.UNPACK_IMAGE_HEIGHT,h/2);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,back/2,right/2,top/2,size/2,g.RGBA,g.UNSIGNED_BYTE,
                            ahead?.velocity??this.flow,w*h*back/2);
            gpu.bind(gas,slot.products,g.TEXTURE_3D);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,back/2,right/2,top/2,size/2,g.RED,g.UNSIGNED_BYTE,
                            ahead?.products??this.products,w*h*back/8);
            gpu.bind(texture,slot.density,g.TEXTURE_3D);
            g.pixelStorei(g.UNPACK_ROW_LENGTH,w);
            g.pixelStorei(g.UNPACK_IMAGE_HEIGHT,h);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,back,right,top,size,g.RGBA,g.UNSIGNED_BYTE,
                            density,w*h*back*4);
            // A completed GL upload no longer needs the transferred view.
            if(ahead)gpu.padAhead.give(ahead);
            g.pixelStorei(g.UNPACK_ROW_LENGTH,0);
            g.pixelStorei(g.UNPACK_IMAGE_HEIGHT,0);
            slot.source=source;slot.dry=dry;
        }else gpu.bind(texture,slot.density,g.TEXTURE_3D);
    }
    sample(t){
        const list=this.list,slots=this.slots,frame=this.device.frame;
        let i=0;
        while(i+2<list.length&&list[i+1].time<=t)i++;
        const a=list[i],b=list[i+1],dt=b.time-a.time;
        // The flow integrates clear air before startup. If both samples
        // contain only empty runs and the engine start pass is still off,
        // skip the volume altogether. Keep the independent vents visible.
        if(t<=-4&&a.bytes?.byteLength===this.dryBytes&&b.bytes?.byteLength===this.dryBytes){
            frame[103]=0;
            return;
        }
        const start=slots[i%2],end=slots[(i+1)%2];
        this.load('smokeField','windA','hotA',start,a);
        this.load('smokeNext','windB','hotB',end,b);
        const gpu=this.device,g=gpu.g;
        gpu.bind('shadeSteamB',end.density,g.TEXTURE_3D);
        if(this.previous!==a){
            const mask=this.combined;
            mask.fill(0);
            for(let j=0;j<start.support.length;j++){
                if(start.support[j]|end.support[j])mask[j>>>5]|=1<<(j&31);
            }
            const uniforms=gpu.use('medium');
            g.uniform4uiv(uniforms['steamBins[0]'],mask);
            this.previous=a;
        }
        frame[80]=Math.max(0,Math.min(1,(t-a.time)/dt));
        frame[81]=dt;
        frame[82]=Math.max(0,t-b.time);
        for(let j=0;j<3;j++){
            frame[84+j]=frame[100+j]+frame[103]*Math.min(start.bounds[j],end.bounds[j]);
            frame[88+j]=frame[100+j]+frame[103]*Math.max(start.bounds[4+j],end.bounds[4+j]);
        }
    }
}

class VentCache{
    constructor(gpu,list){
        this.gpu=gpu;this.list=list;
        const [w,h,d,hz]=new Int32Array(gpu.memory,gpu.e.ventShape(),4);
        this.dims=[w,h,d];this.hz=hz;this.n=w*h*d;
        this.slots=['ventA','ventB'].map(name=>{
            const g=gpu.g,tex=g.createTexture();
            gpu.bind(name,tex,g.TEXTURE_3D);
            g.texStorage3D(g.TEXTURE_3D,1,g.R8,w,h,d);
            gpu.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
            return {tex,index:-1};
        });
    }
    sample(time){
        const gpu=this.gpu,g=gpu.g;
        const t=(time-this.list[0].time)*this.hz;
        const a=Math.max(0,Math.min(this.list.length-2,Math.floor(t)));
        for(let j=0;j<2;j++){
            const slot=this.slots[(a+j)%2];
            gpu.bind(j?'ventB':'ventA',slot.tex,g.TEXTURE_3D);
            if(slot.index===a+j)continue;
            const bytes=this.list[a+j].bytes;
            gpu.fluid.input.set(bytes);
            const ptr=gpu.e.unpackVent(bytes.length);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,...this.dims,g.RED,g.UNSIGNED_BYTE,
                            new Uint8Array(gpu.memory,ptr,this.n));
            slot.index=a+j;
        }
    }
}

// Uses two of the same units as the prelaunch vent layer. That layer has
// already been drawn into the transparent buffer by the time we get here.
class StartCache{
    constructor(device,list){
        this.gpu=device;this.list=list;
        const g=device.g;
        const [w,,d,h]=new Int32Array(device.memory,device.e.startShape(),4);
        this.dims=[w,h,d];
        this.slots=['startA','startB'].map(id=>{
            const tex=g.createTexture();
            device.bind(id,tex,g.TEXTURE_3D);
            g.texStorage3D(g.TEXTURE_3D,1,g.RGBA8,w,h,d);
            device.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
            return {tex,lights:new Float32Array(16)};
        });
    }
    sample(t){
        const gpu=this.gpu,g=gpu.g;
        gpu.frame.fill(0,180,196);
        if(!(t>-4&&t<-1.5))return;
        const key=Math.max(0,Math.min(this.list.length-2,Math.floor((t+4)*32)));
        this.index=key;
        for(let j=0;j<2;j++){
            const slot=this.slots[(key+j)%2];
            gpu.bind(j?'startB':'startA',slot.tex,g.TEXTURE_3D);
            const slice=this.list[key+j];
            if(slot.source===slice)continue;
            const [w,h,d]=this.dims;
            gpu.fluid.input.set(slice.bytes);
            const pointer=gpu.e.unpackStart(slice.bytes.length);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,w,h,d,g.RGBA,g.UNSIGNED_BYTE,
                new Uint8Array(gpu.memory,pointer,w*h*d*4));
            slot.lights.set(new Float32Array(gpu.memory,gpu.e.startLights(),16));
            slot.source=slice;
        }
        const k=(t+4)*32-key;
        const a=this.slots[key%2].lights,b=this.slots[1-key%2].lights;
        for(let i=0;i<16;i++)gpu.frame[i+180]=a[i]+k*(b[i]-a[i]);
    }
    bind(){
        const gpu=this.gpu;
        for(let j=0;j<2;j++)gpu.bind(j?'startB':'startA',this.slots[((this.index||0)+j)%2].tex,gpu.g.TEXTURE_3D);
    }
}

