// The stencils are drawn once at startup and filtered with the same mip chain
// as the other material maps. Slots correspond to engine/vehicle.hpp.
function createStencils(limit){
    const canvas=document.createElement('canvas');
    canvas.width=canvas.height=Math.min(4096,limit);
    // Keep lettering independent of asynchronous GPU text tiling. Identical
    // atlas pixels matter when rebuilding a paused frame after a reset.
    const ctx=canvas.getContext('2d',{willReadFrequently:true}),r='#b7291b',ink='#1c2125';
    ctx.scale(canvas.width/4096,canvas.height/4096);
    function cell(id,w,h,fn){
        ctx.save();
        ctx.translate((id%4)*1024,Math.floor(id/4)*1024);
        // Match the painted aspect ratio in atlas space. Otherwise the
        // mip footprint of a tall word smears several letters together.
        const sx=id===0?.331:id===1?.093:1;
        const sy=id===2||id===12?.531:id===6?.196:id===3||id===4||id===5||id===7||id>12?.385:1;
        ctx.translate(512*(1-sx),512*(1-sy));
        ctx.scale(sx*1024/w,sy*1024/h);
        ctx.beginPath();ctx.rect(0,0,w,h);ctx.clip();
        ctx.textBaseline='middle';ctx.textAlign='center';ctx.fillStyle=r;
        fn(w,h);ctx.restore();
    }
    function type(text,x,y,w,h,color=r,bold=600){
        ctx.save();ctx.font=bold+' 100px Arial, sans-serif';
        ctx.fillStyle=color;
        ctx.translate(x,y);ctx.scale(w/ctx.measureText(text).width,h/70);
        ctx.fillText(text,0,4);ctx.restore();
    }
    function vertical(id,word){
        cell(id,100,100*word.length,()=>{
            [...word].forEach((c,i)=>type(c,50,100*i+50, c==='I'?23:85,77,r,600));
        });
    }
    vertical(0,'USA');vertical(1,'UNITED STATES');
    function flag(id){cell(id,190,100,()=>{
        ctx.fillStyle='#fffdf3';ctx.fillRect(0,0,190,100);
        ctx.fillStyle='#b82824';
        for(let i=0;i<13;i+=2)ctx.fillRect(0,i*100/13,190,100/13);
        ctx.fillStyle='#183862';ctx.fillRect(0,0,76,700/13);
        ctx.fillStyle='#fff';
        for(let i=0;i<9;i++)for(let j=0;j<6-i%2;j++){
            const x=(j*2+1+i%2)*76/12,y=(i+1)*70/13;
            ctx.beginPath();
            for(let k=0;k<10;k++){
                const a=k*Math.PI/5-Math.PI/2,s=k%2?1:2.34;
                ctx.lineTo(x+s*Math.cos(a),y+s*Math.sin(a));
            }
            ctx.closePath();ctx.fill();
        }
    })}
    flag(2);
    // LM-5 carried a two-line black legend on the quadrant opposite
    // the US flag. Slot 6 is the separate red stencil on Columbia.
    cell(12,153,100,()=>{
        ctx.fillStyle='#f5efdc';ctx.fillRect(0,0,153,100);
        type('UNITED',76.5,26,140,39,ink,700);
        type('STATES',76.5,73,140,39,ink,700);
    });
    cell(8,200,200,()=>{for(let i=0;i<4;i++)
        type('ABCD'[i],(i%2)*100+50,(i>>1)*100+50,65,81,ink,700);
    });
    cell(9,300,300,()=>{for(let i=0;i<9;i++)
        type(String(i+1),i%3*100+50,Math.floor(i/3)*100+50,49,77,ink,700);
    });
    ['','','','S-IC-6','+Y   506','CAUTION','UNITED STATES','S-II-6','','','39 A','','','S-IVB-6N','DANGER','AS-506'].forEach((s,id)=>{
        if(!s)return;
        cell(id,320,100,()=>type(s,160,50,305,74,id===6||id===14?r:ink));
    });
    cell(11,800,400,()=>{
        for(let i=0;i<16;i++)
            type(String(i===15?380:85+i*20),i%4*200+100,Math.floor(i/4)*100+50,136,68,ink,700);
    });
    return canvas;
}
