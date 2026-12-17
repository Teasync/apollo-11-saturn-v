// Follow the advancing steam sheets in the fixed shot independent of
// the eddy texture. Screen-plane displacement at the distance of LC-39A.
// Median filters reject bright fragments, grain and fine tower hardware.
const sharp=require('sharp'),path=require('node:path'),fs=require('node:fs');
const out=process.env.SHOTS||path.join(require('node:os').tmpdir(),'apollo-study');
const median=a=>a.sort((a,b)=>a-b)[a.length>>1];
async function measure(prefix){
    const base=path.join(out,prefix+'wall');
    const meta=JSON.parse(fs.readFileSync(base+'.json'));
    const {width:w,height:h}=await sharp(base+'0.jpg').metadata();
    const scale=meta[0].pixels/914.4;
    const scaleY=scale;
    let bg;
    const series=[];
    for(let i=0;i<meta.length;i++){
        const {t,pixels}=meta[i];
        if(pixels!==meta[0].pixels)throw Error('Focal length changed');
        const a=await sharp(base+i+'.jpg').blur(1.2).raw().toBuffer();
        let limits=[0,0],high=[0,0];
        if(!bg)bg=a;
        for(let x=0;x<w;x++){
            const side=Number(x>w*.5),r=Math.abs(x-w*.5)/scale;
            if(r<35.)continue;
            let count=0,top=0;
            for(let y=h*.21|0;y<h*.545;y++){
                let k=3*(x+y*w);
                let red=a[k]-bg[k],blue=a[k+2]-bg[k+2];
                if(red>32||(red-blue>27&&red>6)){
                    count++;
                    if(!top)top=y;
                }else count=0;
                if(count>5){
                    limits[side]=Math.max(limits[side],r);
                    high[side]=Math.max(high[side],(h*.5-top)/scaleY);
                }
            }
        }
        series.push([t,...limits,...high]);
    }
    console.log(prefix,'MET, outward reach and height on the two sides in m');
    const speeds=[[],[]];
    for(let i=3;i<series.length-4;i++){
        const line=series[i];
        const filt=series.slice(i-2,i+3);
        if(i%12===0)console.log(line[0].toFixed(2),...[1,2,3,4].map(j=>Math.round(median(filt.map(l=>l[j])))));
        for(let j=0;j<2;j++)if(series[i-3][1+j]>60&&line[0]<=.5){
            speeds[j].push((series[i+3][1+j]-series[i-3][1+j])/(series[i+3][0]-series[i-3][0]));
        }
    }
    console.log('median expansion m/s',...speeds.map(q=>Math.round(median(q))));
}
(async()=>{for(let arg of process.argv.slice(2))await measure(arg)})().catch(e=>{console.error(e);process.exitCode=1});

