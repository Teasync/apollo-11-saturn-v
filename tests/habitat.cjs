// Separate lens and camera motion from the movement of the field.
// Use the same shutter samples on either side of a jump to the tower.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const sharp=require('sharp');
const {arm,camera,expose}=require('../tools/film/capture.cjs');
const {view}=require('../tools/film/sequence.cjs');
const width=Number(process.env.GATE||1792),height=Math.round(width*9/16);
const samples=Number(process.env.SAMPLES||9);
require('./browser.cjs')(async(page,dir)=>{
    const tag=process.env.RUN_NAME||'garden';
    await arm(page,width,height,3,true);
    const practice=(a,h,z,y=0,l=1)=>camera({0:-20,4:2,7:a,8:h,9:z,11:y,22:l});
    async function shoot(name,pose){
        const result=await expose(page,0,Array.from({length:samples},()=>pose),'png',{iris:9});
        const image=Buffer.from(result.data,'base64');
        fs.writeFileSync(path.join(dir,tag+'-'+name+'.png'),image);
        return sharp(image).removeAlpha().raw().toBuffer();
    }
    const gate=view(0);
    const station=await shoot('lawn',gate);
    await shoot('tank',view(114));
    await shoot('clearing',practice(2.4,1.189,3.54,-.27,1.39));
    await shoot('road',practice(.309,.858,1.44,-.49,1.25));
    await shoot('uprange',view(371));
    await shoot('coast',view(753));
    const moved=await shoot('wind',Object.assign(gate.slice(),{0:gate[0]+.624}));
    const repeat=await shoot('again',gate);
    assert(repeat.equals(station),'Wind or camera did not rewind');
    let changed=0,sum=0,count=0;
    for(let i=3*width*Math.floor(.85*height);i<station.length;i++){
        const d=Math.abs(station[i]-moved[i]);
        if(d>3)changed++;
        sum+=d;count++;
    }
    console.log('Replayed an identical still. Lower field mean change',sum/count,'fraction over 3',changed/count);
    assert(changed>0&&sum/count<22,'Unexpected movement');
});
