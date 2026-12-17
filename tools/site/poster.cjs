// Render separate camera plates for the site masthead in the film engine.
// These can be reproduced from the full build before encoding the sequence.
const fs=require("node:fs"),path=require("node:path");
const {arm,expose,shutter,camera}=require("../film/capture.cjs");
const proofs=process.env.PROOFS;
const output=process.env.POSTERS;
const views=[
    ['portrait',.75,7,5.93,-.0015,-.029,1.21,.911],
    ['landscape',16/9,7,5.68,-.063,-.003,.956,.907],
    ['square',1.33,7,5.85,-.051,-.009,1.022,.914]
];
require('../../tests/browser.cjs')(async(page,dir)=>{
    const dest=output||dir;
    if(!proofs)fs.mkdirSync(dest,{recursive:true});
    for(const [name,aspect,station,t,x,y,zoom,gain] of views){
        const h=proofs?540:aspect<1?2880:2160;
        const w=Math.round(aspect*h);
        const num=proofs?2:43;
        await arm(page,w,h,3,true);
        const controls=shutter(num).map(s=>camera({0:t+s.offset/72,4:0,5:station,7:x,8:y,9:zoom,14:.4,18:gain}));
        const shot=await expose(page,540,controls,'png',{iris:6,ice:2});
        const out=path.join(dest,(proofs?'pov-':'')+name+'.png');
        fs.writeFileSync(out,Buffer.from(shot.data,'base64'));
        console.log(out,w,h,Math.round(shot.render)+' ms');
    }
});
