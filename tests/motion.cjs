// Deterministic short bursts viewed at a fixed shutter and focus. Keep
// the camera stable while recording the flame and smoke motion.
const fs=require('node:fs'),path=require('node:path');
const prefix=process.argv[2]||'burst';
// Fixed east tripod. Keep scale and horizon unchanged as the fronts cross
// the berm. The burn reaches the trench after the first background exposure.
const bursts=process.argv[3]==='--wall'?[
    ['wall',-2.5,1/24,114,{4:0,5:6,15:0,16:Math.atan2(-12,-914.4),17:.026,20:.225}]
]:JSON.parse(process.argv[3]||JSON.stringify([
    ['pad',-5.2,1/24,120,{4:2,7:.042,8:.15,9:1.307}],
    ['flame',9.75,1/120,24,{4:2,7:.147,8:-.19,9:.215,11:-.47}],
    ['trail',32.,1/60,24,{4:2,7:.07,8:.024,9:2.96,11:-.4}],
    ['fan',148.15,1/30,24,{4:2,7:.23,8:-.26,9:1.53,11:-.428}]
]));
require('./browser.cjs')(async(page,out)=>{
    for(const [name,t,dt,n,control] of bursts){
        const data=await page.evaluate(({control})=>{
            const {player:p,device:d}=preview;
            p.setPlayback(false);
            p.c[4]=2;p.c[5]=p.c[6]=p.c[7]=p.c[8]=p.c[10]=p.c[11]=p.c[14]=p.c[19]=0;
            p.c[9]=1;p.c[13]=2;
            Object.assign(p.c,control);
            p.needsRender=false;
            preview.lockedCamera=p.c.slice();
            return [d.w,d.h];
        },{control});
        let report=[];
        for(let i=0;i<n;i++){
            if(process.env.PACE_MS)await page.waitForTimeout(Number(process.env.PACE_MS));
            const a=await page.evaluate(t=>{
                const {device:d,ctrl:c}=preview,g=d.g;
                c.set(preview.lockedCamera);
                c[0]=t;d.render();
                const image=d.canvas.toDataURL('image/jpeg',.96).split(',')[1];
                const code=g.getError();
                if(code)throw Error('WebGL '+code+' at '+t);
                if(c[4]!==preview.lockedCamera[4]||c[5]!==preview.lockedCamera[5])throw Error('camera override');
                if(c[4]===0&&!c[15]){
                    const view=[...d.frame.slice(0,11),...d.frame.slice(20,23)];
                    if(preview.aim&&preview.burst===preview.lockedCamera&&
                        view.some((v,i)=>Math.abs(v-preview.aim[i])>1e-4))throw Error('tripod moved');
                    preview.aim=view;preview.burst=preview.lockedCamera;
                }
                return {image,period:d.frame[81],phase:d.frame[80],pixels:d.frame[96],distance:d.state[7]};
            },t+i*dt);
            fs.writeFileSync(path.join(out,prefix+name+i+'.jpg'),Buffer.from(a.image,'base64'));
            delete a.image;report.push({t:t+i*dt,...a});
        }
        console.log(name,'frames',n,'MET',t,'to',t+dt*(n-1),data);
        fs.writeFileSync(path.join(out,prefix+name+'.json'),JSON.stringify(report));
    }
});
