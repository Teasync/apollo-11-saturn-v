const {arm,shutter,expose,camera}=require('./capture.cjs');
const fs=require('node:fs'),path=require('node:path');
require('../../tests/browser.cjs')(async (page,out)=>{
    const [w,h]=(process.env.FILM_SIZE||'3840x2160').split('x').map(Number);
    const quality=+process.env.Q||3;
    console.log(await arm(page,w,h,quality,!process.env.NO_MSAA));
    const list=JSON.parse(process.argv[2]);
    const id=process.argv[3]||'study';
    for(let i=0;i<list.length;i++){
        const [label,control,samples=3,rate=1,mode='png',angle=180,lens={}]=list[i];
        const start=Date.now();
        const inputs=shutter(samples).map(({offset})=>camera({...control,
            0:control[0]+rate*offset*angle/(360*24),13:quality}));
        const {data,pixel,queue,render,encode,draws}=await expose(page,i,inputs,mode,lens);
        if(data)fs.writeFileSync(path.join(out,id+label+'.'+mode),Buffer.from(data,'base64'));
        console.log(label,'n',samples,'CPU',Math.round(queue),'GPU',Math.round(render),
            'encode',Math.round(encode),'total',Date.now()-start,'ms',Math.round((data||'').length*.75/1e3),'KB',pixel,draws);
    }
});

