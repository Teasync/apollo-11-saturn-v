// Times include the full tail and are deliberately on either side of
// the shader's cutoffs. The J-2 exhaust tables return for the TLI burn.
const mapPeriods=[
    {label:'Engine flow',keys:['chambers','outerLayer','mixing'],
        textures:['jetMap','shearMap'],method:'installExhaust',windows:[[-4,702],[9856,10206]]},
    {label:'Condensation',keys:['expansion'],
        textures:['sonicMap'],method:'installCondensation',windows:[[56,84]]},
];
// The shader blends the advected 14, 16 and 18 UTC pairs. The second
// wind layer first contributes at date .65. Include the exact boundaries
// to allow for rounding mission time to float in the vertex uniforms.
// Array storage stays allocated. A visited layer can be reused forever.
const skyHours=[
    ['sky14','cloudMap',0,-60,8881],
    ['sky16','cloudMap',2,1679,15543],
    ['sky18','cloudMap',4,8879,15543],
    ['wind14','stormMap',0,-60,15543],
    ['wind16','stormMap',1,6359,15543]
];
for(const [key,name,offset,a,b] of skyHours)
    mapPeriods.push({label:'Weather',keys:[key],textures:[],name,offset,windows:[[a,b]]});
for(const group of mapPeriods){
    group.blocks=[];
    group.present=t=>group.windows.some(([a,b])=>t>=a&&t<=b);
    for(const key of group.keys){
        const block={key,group,info:manifest[key],present:group.present,gpu:true};
        group.blocks.push(block);
        airBlocks.set(key,block);
    }
}
async function unpackTexture(block,signal){
    const bytes=await inflate(block.key);
    if(signal?.aborted)return;
    if(block.group.name){
        const clouds=block.group.name==='cloudMap';
        block.content=clouds?cloudTiles(bytes,2,0)[0]:cloudTiles(bytes,0,1)[1];
        block.ready=block.content.out.byteLength;
    }else{
        block.content=block.key==='outerLayer'?decodeAnnulus(bytes):bytes;
        block.ready=block.content.byteLength;
    }
}
class FlightMaps{
    constructor(d,blank){
        this.d=d;this.blank=blank;
        for(const group of mapPeriods){
            for(const b of group.blocks)if(b.onDevice){
                // A WebGL reset discards all the earlier uploads.
                b.ready=0;b.onDevice=false;
            }
            for(const name of group.textures)this.empty(name);
        }
        this.empty('carrierMap');
    }
    empty(name){
        const d=this.d;
        if(d.tex[name]&&d.tex[name]!==this.blank)d.g.deleteTexture(d.tex[name]);
        d.tex[name]=this.blank;
        d.bind(name,this.blank,d.g.TEXTURE_3D);
    }
    current(t){
        const d=this.d;
        const pending={};
        for(const group of mapPeriods){
            const loaded=group.blocks[0].onDevice;
            if(group.present(t)){
                if(loaded)continue;
                if(group.name){
                    (pending[group.name]??=[]).push([group.offset,group.blocks[0].content]);
                }else d[group.method](...group.blocks.map(b=>b.content));
                for(const b of group.blocks){
                    b.content=null;
                    b.onDevice=true;
                }
            }else if(loaded&&!group.name&&!group.windows.some(([a,b])=>t>=a-.55&&t<=b+.55)){
                for(const name of group.textures)this.empty(name);
                for(const b of group.blocks){
                    b.ready=0;b.onDevice=false;
                }
            }
        }
        for(const name in pending)d.installWeather(name,pending[name]);
        // Pausing, seeking backwards or leaving the launch interval can
        // change the field source while retaining exactly the same time.
        const live=Boolean(d.parcels&&d.motion&&t>=88&&t<=164);
        if(!live)d.parcels?.release();
        if((t<88||t>164||this.raster!==live)&&d.tex.carrierMap!==this.blank){
            this.empty('carrierMap');
            d.lastFanTime=null;
        }
        if(t>=88&&t<=164){
            this.raster=live;
            if(d.tex.carrierMap===this.blank){
                if(live)d.volume('carrierMap',56,56,48,null,false);
                else d.volume('carrierMap',112,112,96,null,false);
            }
            if(live&&d.frame[55]>0&&d.frame[35]===1&&d.frame[43]<.084&&d.lastFanTime!==t)
                d.parcels.solve();
        }
    }
}

