// Relative costs of the actual draw passes. Read back once per batch to
// ensure pending GPU work counts even without WebGL timer query support.
require('./browser.cjs')(async page=>{
 const start=Number(process.argv[2]||4),n=Number(process.argv[3]||22);
 const rows=await page.evaluate(async({start,n})=>{
    const {device:d,player:p}=preview,g=d.g;
    const scene=d.drawScene,quad=d.quad,ms=d.msaa,engine=d.e;
    const sample=d.fluid.sample,vents=d.vents.sample;
    p.pointers.set(0,{});
    const depthRead=()=>g.readPixels(2,2,1,1,g.RGBA,g.UNSIGNED_BYTE,new Uint8Array(4));
    const time=()=>performance.now();
    const report=[];
    for(const omit of ['everything on','secondary shadow','shadows','opaque','sky','smoke march','density rebuild','vent march','indirect','MSAA','everything on']){
        d.drawScene=function(shadow,wide){
            if(omit==='secondary shadow'&&wide||omit==='shadows'&&shadow||omit==='opaque'&&!shadow)return;
            scene.call(this,shadow,wide);
        };
        d.quad=function(name,target){
            if(omit==='sky'&&name==='sky')this.target(target);else quad.call(this,name,target);
        };
        d.msaa=omit==='MSAA'?null:ms;
        let engineTime=0,gi=0;
        d.fluid.sample=function(t){
            const a=time();sample.call(this,omit==='density rebuild'?start:t);engineTime+=time()-a;
        };
        d.vents.sample=function(t){
            if(omit!=='vent march')vents.call(this,t);
        };
        d.e={...engine,preparePuffs(){
            return omit==='vent march'?0:engine.preparePuffs();
        },smokeVolume(){
            const ptr=engine.smokeVolume();
            if(omit==='smoke march')d.frame[103]=0;
            return ptr;
        },illuminate(){
            if(omit==='indirect')return 0;
            const a=time(),ptr=engine.illuminate();
            gi+=time()-a;
            return ptr;
        }};
        for(let i=0;i<6;i++){p.time=start+.13*i;p.draw();}
        depthRead();engineTime=0;gi=0;
        const a=time();
        for(let i=0;i<n;i++){
            p.time=start+i/30;
            p.draw();
            if(i%7===6)await new Promise(r=>setTimeout(r,1));
        }
        depthRead();
        const avg=x=>(x/n).toFixed(2);
        report.push({omit,ms:avg(time()-a),smokeCPU:avg(engineTime),giCPU:avg(gi),error:g.getError()});
    }
    return report;
 },{start,n});
 console.table(rows);
});
