// Use the original WebGL camera, bloom stack, solar meter and shutter
// integral. Only the final display transform differs from the 709 print.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const stages=['common','full.vert','post.frag'].map(name=>
    fs.readFileSync(path.join(__dirname,'../../../shaders',name+'.glsl'),'utf8'));
const addition=fs.readFileSync(path.join(__dirname,'print.glsl'),'utf8');
const card=[0,.005,.1,1,5,18,50,100,203,300,400,600,800,900,950,1000];
const pqUnit=n=>{
    const y=(n/10000)**(2610/16384);
    return ((3424/4096+2413/128*y)/(1+2392/128*y))**(2523/32);
};
const unpack=([r,g,b,a])=>[8*r+(a&7),8*g+((a>>3)&7),4*b+(a>>6)];
async function prepare(page){
    const levels=await page.evaluate(({addition,card,stages})=>{
        const {device:d}=preview,g=d.g,w=d.w,h=d.h;
        const header='#version 300 es\n\n'+stages[0]+'\n';
        const vs=g.createShader(g.VERTEX_SHADER);
        g.shaderSource(vs,header+stages[1]);g.compileShader(vs);
        if(!g.getShaderParameter(vs,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(vs));
        const old=header+stages[2],end='outColor=vec4(y+grain(y),1.);';
        if(!old.includes(end)||!old.includes('void main(){'))throw Error('No linear-light print input');
        const probe='uniform int calibration;\nconst float neutral[16]=float[16]('+
            card.map(n=>n.toFixed(8)).join(',')+');\n'+
            'void main(){\nif(calibration==1){outColor=packNeutral(vec3(neutral[int(gl_FragCoord.x)]));return;}';
        const code=old.replace('void main(){',addition+'\n'+probe)
            .replace(end,'outColor=packPrint(hdr,y+grain(y));');
        const shader=g.createShader(g.FRAGMENT_SHADER);
        g.shaderSource(shader,code);g.compileShader(shader);
        if(!g.getShaderParameter(shader,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(shader));
        const program=g.createProgram();
        g.attachShader(program,vs);g.attachShader(program,shader);
        g.linkProgram(program);g.deleteShader(shader);g.deleteShader(vs);
        if(!g.getProgramParameter(program,g.LINK_STATUS))throw Error(g.getProgramInfoLog(program));
        g.useProgram(program);
        const u={};
        for(let i=0;i<g.getProgramParameter(program,g.ACTIVE_UNIFORMS);i++){
            const name=g.getActiveUniform(program,i).name;
            const loc=u[name]=g.getUniformLocation(program,name);
            if(loc&&name in d.units)g.uniform1i(loc,d.units[name]);
        }
        const index=g.getUniformBlockIndex(program,'CameraBlock');
        if(index===g.INVALID_INDEX||!u.calibration)throw Error('Missing print uniforms');
        g.uniformBlockBinding(program,index,0);
        d.programs.masterPrint={program,u};
        const target=d.makeTarget(w,h,true,false,false,g.RGBA8);
        const data=d.pqBytes=new Uint8Array(w*h*4);
        d.pqTransfer=(calibrate=false)=>{
            const dithering=g.isEnabled(g.DITHER);
            g.disable(g.DITHER);
            try{
                if(g.isEnabled(g.BLEND))throw Error('Unexpected blend state');
                d.target(target);
                d.use('masterPrint');g.uniform1i(u.calibration,Number(calibrate));
                if(calibrate)g.viewport(0,0,16,1);
                g.bindVertexArray(d.empty);g.drawArrays(g.TRIANGLES,0,3);
                g.readPixels(0,0,calibrate?16:w,calibrate?1:h,g.RGBA,g.UNSIGNED_BYTE,data);
                if(g.isContextLost()||g.getError())throw Error('Failed HDR readback');
            }finally{
                if(dithering)g.enable(g.DITHER);
                d.target(null);d.use('post');
            }
        };
        if(!data.toBase64)throw Error('The HDR camera requires Uint8Array.toBase64');
        // Bind the five texture units as in the final print. The scene
        // itself will be drawn before the first production frame.
        d.bind('mainTex',d.effects.tex);
        d.bind('depthTex',d.main.depth);
        d.bind('bloomTex',d.up[0].tex);
        d.bind('lightTex',d.meter.tex);
        d.bind('nextTex',d.up[2].tex);
        d.pqTransfer(true);
        return Array.from(data.slice(0,64));
    },{addition,card,stages});
    let worst=0;
    for(const [i,n] of card.entries()){
        const val=unpack(levels.slice(i*4,i*4+4));
        const expected=pqUnit(n)/pqUnit(1000);
        for(const [c,v] of val.entries()){
            const exact=(c===2?1023:2047)*expected;
            worst=Math.max(worst,Math.abs(v-exact));
        }
    }
    assert(worst<1.12,'Transfer ramp maximum error '+worst);
    return {points:card.length,error:worst};
}
async function transfer(page,width,height){
    await page.evaluate(()=>preview.device.pqTransfer());
    // Stay below transport message limits. Every slab is unpremultiplied
    // data from an RGBA8 FBO, including the residual channel.
    const buffer=Buffer.allocUnsafe(width*height*4);
    const chunk=9*1024*1024;
    for(let i=0;i<buffer.length;i+=chunk){
        const n=Math.min(buffer.length-i,chunk);
        const data=await page.evaluate(([i,n])=>preview.device.pqBytes.subarray(i,i+n).toBase64(),[i,n]);
        assert.equal(buffer.write(data,i,n,'base64'),n);
    }
    return buffer;
}
module.exports={prepare,transfer,pqUnit,unpack,card,stages};
