// Isolate solar visibility inside the launch volume and the shadow on
// terrain. Both controls use the exact same camera and mission time.
// Pixel differences are in display code values, not incident irradiance.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const sharp=require('sharp');
const {arm,camera,expose}=require('../tools/film/capture.cjs');
const {view}=require('../tools/film/sequence.cjs');
const width=1152,height=648;
require('./browser.cjs')(async(page,dir)=>{
    const tag=process.env.RUN_NAME||'steam';
    await arm(page,width,height,3,true);
    await page.evaluate(()=>{
        const d=preview.device,code=source['medium.frag.glsl'];
        const clear=code.replace('float beam=incoming.x,up=incoming.y;',
            'float beam=1.,up=incoming.y;');
        if(clear===code)throw Error('Missing launch light path');
        source['clearBeam.glsl']=clear;
        d.makeProgram('clearBeam','clearBeam');
        d.original=d.programs.medium;
        const sample=d.fluid.sample.bind(d.fluid);
        d.fluid.sample=t=>{
            sample(t);
            if(d.condition==='clear')d.frame[103]=0;
        };
        const render=d.quad.bind(d);
        d.quad=(name,fb)=>{
            if(name==='medium'&&d.condition==='terrain'){
                // Hide the steam in the eye ray after surface illumination.
                const g=d.g;
                d.frame[103]=0;
                g.bindBuffer(g.UNIFORM_BUFFER,d.ubo);
                g.bufferSubData(g.UNIFORM_BUFFER,0,d.frame);
            }
            render(name,fb);
        };
    });
    async function shoot(label,mode,pose){
        await page.evaluate(mode=>{
            const d=preview.device;
            d.condition=mode;
            d.programs.medium=mode==='open'?d.programs.clearBeam:d.original;
            d.fluid.previous=null;
        },mode);
        const exposure=await expose(page,534,Array.from({length:5},()=>pose),'png');
        const image=Buffer.from(exposure.data,'base64');
        fs.writeFileSync(path.join(dir,tag+'-'+label+'.png'),image);
        return sharp(image).greyscale().raw().toBuffer();
    }
    const overhead=time=>camera({0:time,4:2,7:2.4,8:1.17,9:3.76,11:-.33,22:1.36});
    const original=await shoot('volumetric','full',view(534));
    const open=await shoot('unshadowed','open',view(534));
    const terrain=await shoot('terrain','terrain',overhead(8.1));
    const clear=await shoot('clear','clear',overhead(8.1));
    const early=await shoot('ground-early','terrain',overhead(.33));
    const control=await shoot('clear-early','clear',overhead(.33));
    const replay=await shoot('again','full',view(534));
    assert(original.equals(replay),'Lighting changed after a seek');
    const areas={};
    for(const [label,a,b] of [['cloud',original,open],['land',terrain,clear],['land-early',early,control]]){
        const delta=Buffer.alloc(a.length);let affected=0,depth=0;
        for(let i=0;i<a.length;i++){
            let shadow=b[i]-a[i];
            delta[i]=Math.max(0,Math.min(255,shadow*3));
            if(shadow>12){affected++;depth+=shadow}
        }
        console.log(label,affected,'pixels darkened by >12; mean loss',Number((depth/affected).toFixed(1)));
        assert(affected>3000&&depth/affected>20,'Weak shadow '+label);
        areas[label]=affected;
        await sharp(delta,{raw:{width,height,channels:1}}).png().toFile(path.join(dir,tag+'-'+label+'.png'));
    }
    // The tracking camera moves up with the ascending vehicle, so the
    // ground occupies fewer pixels per metre later in the shot. The
    // projected footprint must still grow as the cloud spreads.
    assert(areas.land>1.5*areas['land-early'],'Static steam footprint');
});
