// Encode the renderer's phone-resolution texture levels and responsive
// photographic plates. Preserve the red-channel data in the lights map.
const sharp=require('sharp');
const fs=require('node:fs'),path=require('node:path');
const [asset,out]=process.argv.slice(2);
const touch={
    county:2048,district:2048,region:1536,lagoon:2048,earth:3072,
    night:2048,moon:1536,turf:816
};
async function write(){
    fs.mkdirSync(out,{recursive:true});
    for(const [stem,cap] of Object.entries(touch)){
        const src=path.join(asset,stem+'.jpg'),target=path.join(out,stem+'.jpg');
        if(fs.existsSync(target)&&fs.statSync(target).mtimeMs>Math.max(fs.statSync(src).mtimeMs,fs.statSync(__filename).mtimeMs))continue;
        const image=sharp(src).resize(cap,cap,{fit:'inside',kernel:'lanczos3',withoutEnlargement:true});
        if(stem==='night')image.extractChannel(0);
        await image.jpeg({quality:94,chromaSubsampling:'4:4:4',optimiseCoding:true}).toFile(target);
    }
    for(const [id,heights] of Object.entries({portrait:[1080,1920,2880],landscape:[1080,1800],square:[1440]})){
        const src=path.join(asset,'site',id+'.png');
        if(!fs.existsSync(src))continue;
        for(const h of heights){
            const target=path.join(out,id+h+'.webp');
            if(fs.existsSync(target)&&fs.statSync(target).mtimeMs>Math.max(fs.statSync(src).mtimeMs,fs.statSync(__filename).mtimeMs))continue;
            await sharp(src).resize({height:h}).webp({quality:91,effort:6,smartSubsample:true}).toFile(target);
        }
    }
}
write().catch(e=>{console.error(e);process.exitCode=1})
