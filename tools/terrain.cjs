// Convert USGS NAIP Plus orthophotos into water *data* for surface
// rendering. The inputs remain unmodified. Run from the repository root
// using Node with Sharp. Units are metres, local east and south from 39A.
const fs=require('node:fs'),z=require('node:zlib'),sharp=require('sharp');
const N=2048;
const fields=new Uint8Array(3*N*N),vegetation=new Uint8Array(256*256);
const limit=(x,a,b)=>Math.min(Math.max(x,a),b);
const ease=(a,b,n)=>{const t=limit((n-a)/(b-a),0,1);return t*t*(3-2*t)};
function coordinate(x,o,size,n){return limit(Math.floor(((x-o)/size+.5)*n),0,n-1)}
function field(x,n,o,size){return o+size*((x+.5)/n-.5)}
async function survey(name,channel,x0,z0,size){
    const {data:a,info:{width:w,height:h}}=await sharp('assets/'+name+'.jpg').removeAlpha().raw().toBuffer({resolveWithObject:true});
    const stride=w+1,first=new Float64Array((h+1)*stride),second=new Float64Array((h+1)*stride);
    // Integral images provide the spatial variance of reflected light.
    // Smooth standing water and the mottled scrub differ even where the
    // ponds on either side of a mosaic boundary have different colours.
    for(let j=0;j<h;j++){
        let total=0,squared=0;
        for(let i=0;i<w;i++){
            const k=(i+j*w)*3,p=(j+1)*stride+i+1;
            const l=a[k]*.29+a[k+1]*.58+a[k+2]*.13;
            total+=l;squared+=l*l;
            first[p]=first[p-stride]+total;second[p]=second[p-stride]+squared;
        }
    }
    const spread=(x,y,r)=>{
        const i=Math.max(0,x-r),t=Math.max(0,y-r),u=Math.min(x+r+1,w),v=Math.min(y+r+1,h);
        const count=(u-i)*(v-t);
        const mean=s=>(s[u+v*stride]+s[i+t*stride]-s[i+v*stride]-s[u+t*stride])/count;
        return Math.sqrt(Math.max(0.,mean(second)-mean(first)**2));
    };
    const temp=new Float32Array(N*N),sea=new Float32Array(N);
    const step=size/N;
    for(let j=0;j<N;j++){
        const y=Math.floor((j+.5)*h/N),south=field(j,N,z0,size);
        let count=0,seaward=N;
        for(let i=0;i<N;i++){
            const x=Math.floor((i+.5)*w/N),east=field(i,N,x0,size),k=(x+y*w)*3;
            const r=a[k],g=a[k+1],b=a[k+2];
            const blueish=g-r>20&&b-r>17;
            if(south*.669-590<east&&blueish)count++;else count=0;
            if(count>=4&&seaward===N)seaward=i-3;
            // Narrow ditches have dark beds. Mask runways and concrete.
            const sigma=spread(x,y,channel?2:4),wide=spread(x,y,channel?6:13);
            const flat=ease(5.95,2.41,sigma)*(.42+.58*ease(9.5,2.5,wide));
            const dark=ease(84,52,Math.max(r,g));
            const bright=ease(169,123,.5*(r+g));
            const enclosed=1-ease(383,459,Math.max(Math.abs(south),Math.abs(east),.7071*(Math.abs(east)+Math.abs(south))));
            temp[j*N+i]=Math.max(.814*dark,flat*bright)*(1-enclosed);
        }
        sea[j]=seaward;
    }
    // Filter breaks caused by surf and the seams of adjacent exposures.
    // Store horizontal distance to the breakers as a separate field.
    let last=N;
    for(let j=0;j<N;j++){
        const row=Array.from(sea.slice(Math.max(0,j-9),Math.min(N,j+10))).sort((a,b)=>a-b);
        const coast=row[Math.floor(row.length*.5)];
        last=j?last*.21+coast*.79:coast;
        for(let i=0;i<N;i++){
            const k=i+j*N;
            let avg=0;
            for(let u=-1;u<=1;u++)for(let v=-1;v<=1;v++){
                avg+=temp[limit(i+u,0,N-1)+limit(j+v,0,N-1)*N]*(u?1:2)*(v?1:2);
            }
            const water=ease(.176,.721,avg/16);
            fields[k*3+channel]=Math.round(water*31)*(255/31);
            if(channel)fields[k*3+2]=limit(Math.round(((i-last)*step+65)*.826),0,255);
        }
    }
    // Isolated glints in the survey create small holes in the variance
    // mask. Flood fill the complement. Only repair interior holes smaller
    // than a local stand of scrub, keeping peninsulas connected to land.
    const seen=new Uint8Array(N*N),stack=new Int32Array(N*N);
    const maxHole=channel===0?194:18;
    const offsets=[1,-1,N,-N];
    let repaired=0;
    for(let k=0;k<N*N;k++){
        if(seen[k]||fields[3*k+channel]>238)continue;
        seen[k]=1;stack[0]=k;
        let border=false,n=1;
        for(let i=0;i<n;i++){
            const p=stack[i],x=p%N;
            if(p<N||p>=N*(N-1)||x===0||x===N-1){border=true;continue;}
            for(const delta of offsets){
                const q=p+delta;
                if(seen[q]||fields[3*q+channel]>238)continue;
                seen[q]=1;stack[n++]=q;
            }
        }
        if(!border&&n<=maxHole){
            repaired++;
            for(let j=0;j<n;j++)fields[3*stack[j]+channel]=255;
        }
    }
    console.log(name,'enclosed glint regions',repaired);
    for(let j=0;j<256;j++)for(let i=0;i<256;i++){
        const east=((i+.5)/256-.5)*3072+15,south=((j+.5)/256-.5)*3072+6;
        const x=coordinate(east,x0,size,N),y=coordinate(south,z0,size,N);
        if(x<=8||y<=8||x>=N-9||y>=N-9)continue;
        const k=(coordinate(east,x0,size,w)+coordinate(south,z0,size,h)*w)*3;
        if(channel===0){
            for(let u=-4;u<=4;u+=2)for(let v=-4;v<=4;v+=2){
                const q=3*(x+u+(y+v)*N);
                if(fields[q]>.29*255||a[k]+a[k+1]>359)vegetation[i+j*256]=1;
            }
        }else if(fields[3*(x+y*N)+1]>.426*255||fields[3*(x+y*N)+2]>8){
            vegetation[i+j*256]=1;
        }
    }
}
(async()=>{
    await survey('district',0,-550,131,3700);
    await survey('county',1,-1810,570,12400);
    fs.writeFileSync('assets/wetlands.gz',z.gzipSync(fields,{level:9}));
    let rows=['// Water, beach and cleared roads, generated by tools/terrain.cjs.'];
    for(let y=0;y<256;y++){
        let list=[];
        for(let x=0;x<256;x+=32){
            let mask=0;for(let i=0;i<32;i++)mask|=vegetation[x+i+y*256]<<i;
            list.push('0x'+(mask>>>0).toString(16).padStart(8,'0')+'u');
        }
        rows.push('    {'+list.join(',')+'},');
    }
    fs.writeFileSync('engine/wetlands.inc',rows.join('\n')+'\n');
    if(process.env.MAP_TEST){
        // Diagnostic false colour, only for inspecting the generated fields.
        const debug=Buffer.from(fields);
        for(let k=0;k<N*N;k++)debug[3*k+2]=Math.min(255,debug[k*3+2]*2);
        await sharp(debug,{raw:{width:N,height:N,channels:3}}).resize(896).jpeg().toFile(process.env.MAP_TEST);
    }
    console.log('Classified',vegetation.reduce((s,k)=>s+k,0),'of 65,536 vegetation cells as unsuitable.');
})().catch(e=>{console.error(e);process.exitCode=1});
