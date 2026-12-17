// Project each 4K frame through the C++ camera at the centre of exposure.
// Usage: node tools/film/inspect.cjs /path/to/projection
const {edit,frames,view}=require('./sequence.cjs');
const cp=require('node:child_process'),assert=require('node:assert/strict');
const [w,h]=[3840,2160];
const track=Array.from({length:frames},(_,i)=>{
    const c=view(i);c[1]=w/h;c[2]=w;c[3]=h;return c.join(' ');
}).join('\n')+'\n';
const rows=cp.execFileSync(process.argv[2],[],{input:track,maxBuffer:1e8}).toString()
    .trim().split('\n').map(l=>l.split(' ').map(Number));
assert(rows.length===frames);
const inside=(x,y,z)=>x>=0&&x<=w&&y>=0&&y<=h&&z>.1;
const dist=(a,b,i,n)=>Math.hypot(...a.slice(i,i+n).map((x,j)=>x-b[i+j]));
console.log('Shot     Pan  Centre  Max px/frame   peak at   blur per sample    tip margin');
for (const s of edit){
    let pan=0,centre=0,fast=0,index=0,margin=1e6;
    for(let n=s.start;n<s.end;n++){
        const a=rows[n],b=n===s.start?a:rows[n-1];
        assert(a.every(Number.isFinite));
        pan=Math.max(pan,dist(a,b,3,3)*a[0],dist(a,b,6,3)*a[0],dist(a,b,9,3)*a[0]);
        centre=Math.max(centre,dist(a,b,12,2));
        for(let j=15;j<a.length;j+=3){
            if(!inside(...a.slice(j,j+3))||!inside(...b.slice(j,j+3)))continue;
            const v=dist(a,b,j,2);
            if(v>fast){fast=v;index=n}
        }
        const j=a.length-9;
        const x=a[j],y=a[j+1];
        margin=Math.min(margin,x,y,w-x,h-y);
    }
    const columns=[s.id,pan,centre,fast,index,Math.max(pan,fast)*s.angle/360/s.samples,margin];
    console.log(columns.map((v,i)=>(i===5?v.toFixed(2):Math.round(v).toString()).padStart([3,9,8,10,11,15,16][i])).join(''));
}
