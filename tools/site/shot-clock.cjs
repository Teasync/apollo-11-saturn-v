// Package the actual camera and time curves driving the film. Check
// each exposure midpoint against the render driver before publishing.
const {edit,at,track,view,frames,fps}=require('../film/sequence.cjs');
const {camera}=require('../film/capture.cjs');
const assert=require('node:assert/strict');
const vm=require('node:vm');
const fs=require('node:fs'),path=require('node:path');
const target=path.resolve(__dirname,'../../web/05-film-clock.js');
const code='// Generated from the film edit by node tools/site/shot-clock.cjs --write\n'+
    'const filmClock=(()=>{\n'+
    'const edit='+JSON.stringify(edit)+',frames='+frames+',fps='+fps+';\n'+
    [camera,at,track,view].join('\n')+'\n'+
    'return {edit,at,view,frames,fps};\n})();\n';
const api=vm.runInNewContext(code+'\nfilmClock');
for(let i=0;i<frames;i++){
    assert.deepEqual([...api.view(i)],view(i));
    assert.equal(api.at(i).id,at(i).id);
}
console.error('Matched all',frames,'film frames and',edit.length,'cuts.');
if(process.argv.includes('--write'))fs.writeFileSync(target,code);
else if(process.argv.includes('--check')){
    assert(fs.readFileSync(target,'utf8')===code,'Run node tools/site/shot-clock.cjs --write to refresh the camera curves.');
}else process.stdout.write(code);
