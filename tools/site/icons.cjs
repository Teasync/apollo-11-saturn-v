// Render the player patch for the Home Screen. Keep the emblem inside
// the circular 80% safe zone used by adaptive icon masks.
const fs=require('node:fs'),path=require('node:path'),sharp=require('sharp');
const dir=process.argv[2];
const mark=fs.readFileSync(path.join(dir,'mark.svg'),'utf8');
const paths=mark.slice(mark.indexOf('>')+1,mark.indexOf('</svg>'));
async function icon(size,scale){
    const svg='<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 56 56">'+
        '<defs><radialGradient id="atmosphere" cx="26%" cy="0%" r="116%">'+
        '<stop stop-color="#19456c"/><stop stop-color="#0c2944" offset=".52"/>'+
        '<stop stop-color="#051222" offset="1"/></radialGradient></defs>'+
        '<rect width="56" height="56" fill="url(#atmosphere)"/>'+
        '<g color="#fff" fill="none" transform="translate(28 28) scale('+scale+') translate(-28 -28)">'+
        paths+'</g></svg>';
    const name='app-'+size+'.png';
    await sharp(Buffer.from(svg)).resize(size,size).removeAlpha().png().toFile(path.join(dir,name));
    const meta=await sharp(path.join(dir,name)).metadata();
    if(meta.width!==size||meta.height!==size||meta.hasAlpha)throw Error('Invalid '+name);
}
Promise.all([icon(180,.84),icon(192,.90),icon(512,.825)]).catch(error=>{console.error(error);process.exitCode=1});

