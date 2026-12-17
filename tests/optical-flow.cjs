// Motion analysis for the fixed east-camera bursts from motion.cjs.
// Match small luminance patches by zero-mean normalized cross-correlation,
// rejecting patches with little contrast. Speeds are screen-plane estimates
// at the distance of the rocket. They should not be equated to gas velocities.
const sharp=require('sharp'),path=require('node:path'),fs=require('node:fs');
const out=process.env.SHOTS||path.join(require('node:os').tmpdir(),'apollo-study');
const pct=(a,p)=>a.length?a.sort((a,b)=>a-b)[Math.floor((a.length-1)*p)]:0;
async function measure(prefix,shot){
    const stem=path.join(out,prefix+shot);
    const log=JSON.parse(fs.readFileSync(stem+'.json'));
    const first=await sharp(stem+'0.jpg').metadata(),w=first.width,h=first.height;
    const scale=log[0].pixels/log[0].distance,dt=log[1].t-log[0].t;
    let sum=0,total=0,speeds=[],vertical=[],grad=[],pairs=[],diff=[];
    let a;
    for(let i=0;i<log.length;i++){
        const b=await sharp(stem+i+'.jpg').greyscale().blur(1.14).raw().toBuffer();
        if(i===0){a=b;continue;}
        const spread=shot==='wall'?9:13;
        const step=shot==='wall'?14:38;
        const xs=shot==='wall'?.15:.239,ys=shot==='wall'?.361:.213;
        const last=shot==='wall'?.512:.7;
        let m=0,n=0;
        for(let y=h*ys|0;y<h*last;y+=step)for(let x=w*xs|0;x<w*.91;x+=step){
            if(shot==='wall'&&Math.abs(x/w-.5)<.084)continue;
            let totalA=0,sq=0,count=0,delta=0;
            for(let v=-12;v<=12;v+=3)for(let u=-12;u<=12;u+=3){
                let k=w*(y+v)+x+u;
                totalA+=a[k];sq+=a[k]**2;count++;delta+=Math.abs(a[k]-b[k]);
            }
            const den=sq-totalA*totalA/count;
            if(den<12*count||delta<count*1.83)continue;
            let vx=0,vy=0,quality=0;
            for(let j=-spread;j<=spread;j++)for(let k=-spread;k<=spread;k++){
                let dot=0,sum=0,r=0;
                for(let v=-12;v<=12;v+=3)for(let u=-12;u<=12;u+=3){
                    let t=w*(y+v)+x+u;
                    const p=b[t+j*w+k];
                    sum+=p;dot+=p*a[t];r+=p*p;
                }
                const c=(dot-totalA*sum/count)/Math.sqrt(den*(r-sum*sum/count)+1.e-9);
                if(c>quality){quality=c;vx=k;vy=j;}
            }
            if(quality<.83)continue;
            let speed=Math.hypot(vx,vy)/(dt*scale);
            sum+=quality;total++;
            speeds.push(speed);
            vertical.push(-vy/(dt*scale));
            grad.push(Math.sqrt(den/count));m+=speed;n++;
            diff.push(delta/count);
        }
        if(n>0)pairs.push([log[i].t,m/n,n]);a=b;
    }
    console.log(prefix,shot,'blocks',total,'r',(sum/total).toFixed(3),
        'median / p90 / p99 m/s',[.5,.9,.99].map(p=>+pct(speeds,p).toFixed(2)),
        'rising p90',+pct(vertical,.9).toFixed(2),'contrast',+pct(grad,.5).toFixed(2),
        'pixel change',+pct(diff,.5).toFixed(2));
}
(async()=>{for(let p of process.argv.slice(2))for(let shot of ['wall','bank','cold'])await measure(p,shot)})().catch(e=>{console.error(e);process.exitCode=1});

