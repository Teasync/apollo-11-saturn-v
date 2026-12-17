// Decode the actual frames of an edit. A small proxy measures motion,
// dynamic range, and possible single-frame discontinuities at shot scale.
// Metric is an average, unsigned RGB change on an 8-bit scale.
const sharp=require('sharp');
const path=require('node:path');
const assert=require('node:assert/strict');
async function inspect(folder,name,start,count,digits=5,ext='png',stride=1){
    const file=i=>path.join(folder,name+String(i).padStart(digits,'0')+'.'+ext);
    const frames=[],pending=[];
    let last=null,last2=null;
    async function proxy(i){
        return sharp(file(start+(i-start)*stride),{sequentialRead:true}).resize(192,108,{fit:'fill'})
            .removeAlpha().raw().toBuffer();
    }
    const differences=(l,r)=>{
        let s=0;
        for(let j=0;j<l.length;j++)s+=Math.abs(l[j]-r[j]);
        return s/l.length;
    };
    for(let i=start;i<start+count+4;i++){
        if(i<start+count)pending.push(proxy(i));
        if(i-start<4)continue;
        let n=i-4;
        const current=await pending.shift();
        let light=0,bright=0;
        for(let j=0;j<current.length;j+=3){
            const luma=.2126*current[j]+.7152*current[j+1]+.0722*current[j+2];
            light+=luma;bright=Math.max(luma,bright);
        }
        const frame={n:start+(n-start)*stride,light:3*light/current.length,bright};
        if(last){
            frame.delta=differences(current,last);
            frame.luminance=Math.abs(frame.light-frames.at(-1).light);
            if(last2){
                const excess=frames.at(-1).delta+frame.delta-differences(current,last2);
                frames.at(-1).impulse=Math.max(0,excess*.5);
            }
        }
        assert(frame.bright>5&&frame.light<254,'empty frame '+n);
        frames.push(frame);last2=last;last=current;
    }
    return frames;
}
function report(frames){
    const stats={frames:frames.length};
    for(const key of ['light','delta','luminance','impulse']){
        const sorted=frames.filter(f=>Number.isFinite(f[key])).sort((a,b)=>a[key]-b[key]);
        if(!sorted.length)continue;
        const get=f=>+f[key].toFixed(3);
        stats[key]={min:get(sorted[0]),median:get(sorted[sorted.length>>1]),peak:get(sorted.at(-1)),where:sorted.at(-1).n};
    }
    return stats;
}
if(require.main===module){
    const [folder,name,start,count,digits,ext]=process.argv.slice(2);
    inspect(folder,name,+start,+count,+digits||5,ext).then(a=>console.log(report(a))).catch(e=>{console.error(e);process.exitCode=1});
}
module.exports={inspect,report};
