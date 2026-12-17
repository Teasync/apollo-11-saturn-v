// Exercise the actual player, including its on-demand fields and view scale.
// Run with --site for a touch viewport on the loopback preview.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const sharp=require('sharp');
const phone=process.argv.includes('--site');

async function snapshot(page,out,name,t,zoom,moving){
    await page.evaluate(({t,zoom,moving})=>{
        const p=preview.player;
        p.setPlayback(false);p.audio.muted=true;p.shake=false;
        p.focus=0;p.mode=zoom?0:2;p.presets[0]=2;
        p.scrubbing=moving;
        p.seek(t);
        p.c.set(zoom?[0,0,zoom,0,0]:[.14,-.04,.65,0,-.21],7);
        p.draw(true);
    },{t,zoom,moving});
    await page.waitForFunction(()=>!preview.player.awaitingAir&&!preview.player.needsRender,null,{timeout:60000});
    const shot=await page.evaluate(()=>{
        const {device:d,player:p}=preview;
        p.draw(true);
        return {image:d.canvas.toDataURL().split(',')[1],frame:Array.from(d.frame.slice(0,60)),error:d.g.getError()};
    });
    assert.equal(shot.error,0);
    assert(Math.abs(shot.frame[11]-t)<.001,'Stale frame');
    const bytes=Buffer.from(shot.image,'base64');
    fs.writeFileSync(path.join(out,(phone?'phone-':'desktop-')+name+'.png'),bytes);
    const {data,info:{width:w,height:h}}=await sharp(bytes).removeAlpha().raw().toBuffer({resolveWithObject:true});
    return {data,w,h,f:shot.frame};
}

// A narrow lens used to move background samples hundreds of pixels between
// adjacent rays. Count isolated high-frequency variation, allowing sharp
// vehicle edges and the print grain. Also reject a missing or blank plume.
function sparkle({data,w,h}){
    let specks=0,warm=0;
    for(let y=1;y<h-1;y++)for(let x=1;x<w-1;x++){
        const i=(w*y+x)*3;
        let peak=0;
        for(let k=i;k<i+3;k++){
            const mean=.25*(data[k-3]+data[k+3]+data[k-3*w]+data[k+3*w]);
            peak=Math.max(peak,Math.abs(data[k]-mean));
        }
        specks+=peak>26;
        warm+=data[i]>data[i+2]+25;
    }
    return {specks:specks/(w*h),warm:warm/(w*h)};
}

// Project two strips just outside the S-IC skirt and one in the trailing
// exhaust, in metres from the exit plane. The latter should stay luminous
// as the expanding plume stops illuminating the sides of the booster.
function plume({data,w,h,f}){
    const a=f.slice(32,35),e=f.slice(28,31);
    const side=[a[1]*f[10]-a[2]*f[9],a[2]*f[8]-a[0]*f[10],a[0]*f[9]-a[1]*f[8]];
    const len=Math.hypot(...side);
    function energy(z0,z1,r0,r1){
        let sum=0,n=0;
        for(let z=z0;z<=z1;z+=.25)for(let r=r0;r<=r1;r+=.25){
            const v=e.map((q,i)=>q+z*a[i]+r*side[i]/len);
            const dot=i=>f[i]*v[0]+f[i+1]*v[1]+f[i+2]*v[2];
            const scale=h*.5/(f[3]*dot(8));
            const x=Math.floor(w*.5+scale*dot(0)),y=Math.floor(h*.5-scale*dot(4));
            if(x<0||y<0||x>=w||y>=h)continue;
            const i=(y*w+x)*3;
            // At center engine cutoff the flare can saturate all three
            // channels. Count warm orange and clipped white equally here.
            sum+=Math.max(0,data[i]-data[i+2],2*(data[i]-215));n++;
        }
        assert(n>80,'Sample region outside the view');
        return sum/n;
    }
    return {skirt:Math.max(energy(7,15,7,9),energy(7,15,-9,-7)),aft:energy(-20,-8,-3,3)};
}

async function check(page,out){
    const issues=[];
    for(const [t,z,moving] of [[81,.09,true],[83,.1,true],[83,.038,false],[83,.001,true],[83,.001,false],[87,.09,true]]){
        const name='press-'+t+'-'+z+(moving?'-drag':'');
        const shot=await snapshot(page,out,name,t,z,moving);
        const {specks,warm}=sparkle(shot);
        console.log(name,shot.w+'x'+shot.h,'outliers',specks.toFixed(5),'warm',warm.toFixed(3));
        if(warm<.01||warm>.99)issues.push('Missing plume or background in '+name);
        if(specks>.012)issues.push('Unstable refraction in '+name);
    }
    for(const t of [130,135.82,152]){
        const name='skirt-'+t;
        const {skirt,aft}=plume(await snapshot(page,out,name,t,0,false));
        console.log(name,'glow at skirt',skirt.toFixed(1),'behind nozzles',aft.toFixed(1));
        if(skirt>22||aft<40)issues.push('Exhaust direction in '+name);
    }
    assert.deepEqual(issues,[]);
}

async function site(){
    const {chromium}=require('playwright'),{open,launch}=require('./site.cjs');
    const mac=process.platform==='darwin';
    const executablePath=process.env.CHROME_PATH||(mac?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined);
    const browser=await chromium.launch({executablePath,headless:true,
        args:['--enable-webgl',mac?'--use-angle=metal':'--enable-unsafe-swiftshader']});
    const errors=[];
    try{
        const page=await open(browser,true,errors);
        await launch(page);
        await check(page,process.env.SHOTS||os.tmpdir());
        assert.deepEqual(errors,[]);
    }finally{await browser.close()}
}
if(phone)site().catch(e=>{console.error(e);process.exitCode=1});
else require('./browser.cjs')(check);
