// Estimate relative scrub cover from the finer aerial survey. The same
// 12 m cells as the wetland mask hold four levels of suitability for a
// low, irregular understory. These are proxies for height and density.
const fs=require('node:fs'),sharp=require('sharp');
const sat=x=>Math.min(1,Math.max(0,x));
async function run(){
    const {data,info:{width,height}}=await sharp('assets/district.jpg').removeAlpha().raw().toBuffer({resolveWithObject:true});
    const words=[],counts=new Uint32Array(4);
    for(let j=0;j<256;j++){
        const row=[];
        for(let k=0;k<16;k++){
            let word=0;
            for(let a=0;a<16;a++){
                const x=(k*16+a-127.5)*12+15;
                const z=(j-127.5)*12+6;
                const i0=Math.floor(width*(.5+(x+550)/3700));
                const j0=Math.floor(height*(.5+(z-131)/3700));
                let total=0,sq=0,leaves=0;
                if(i0>=6&&i0<width-6&&j0>=6&&j0<height-6){
                    for(let v=-5;v<=5;v++)for(let u=-5;u<=5;u++){
                        const p=3*(i0+u+(j0+v)*width);
                        const r=data[p],g=data[p+1],b=data[p+2];
                        const l=.246*r+.647*g+.107*b;
                        total+=l;
                        sq+=l*l;
                        leaves+=sat((g-r+7)/16)*sat((g-b+2)/18);
                    }
                }
                const mean=total/121;
                const contrast=Math.sqrt(Math.max(0,sq/121-mean*mean));
                const index=sat((contrast-4)/18)*sat((166-mean)/53)*sat(leaves/48);
                const level=Math.round(3.41*index);
                counts[level]++;
                word|=level<<(a*2);
            }
            row.push('0x'+(word>>>0).toString(16).padStart(8,'0')+'u');
        }
        words.push('    {'+row.join(',')+'},');
    }
    console.log('Cover levels',...counts);
    fs.writeFileSync('engine/thickets.inc','// Low scrub cover estimated by tools/canopy.cjs.\n'+words.join('\n')+'\n');
}
run().catch(e=>{console.error(e);process.exitCode=1});
