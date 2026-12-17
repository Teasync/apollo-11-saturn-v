// Feed virtual displays and a non-blocking GPU to the actual pacing code.
const fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path');
const Phone=new Function(fs.readFileSync(path.resolve(__dirname,'../web/06-phone.js'),'utf8')+
    '\nreturn PhonePacing;')();
function study(hz,gpuTime,jitter=0,quality='auto',saver=false){
    const cadence=new Phone(),flight=[],tiers=new Set();
    cadence.savePower(saver);
    let now=0,pending=null,count=0;
    const g={
        TIMEOUT_EXPIRED:2,ALREADY_SIGNALED:1,WAIT_FAILED:3,
        fenceSync(){
            assert.equal(pending,null);
            return pending={due:now+gpuTime(cadence.level,now)};
        },
        clientWaitSync(f,flags,timeout){
            assert.equal(flags,0);assert.equal(timeout,0);
            assert.equal(f,pending);return now+1e-6>=f.due?1:2;
        },
        isContextLost(){return false},
        deleteSync(f){assert.equal(f,pending);pending=null}
    };
    const p={gpu:{g},playing:true,pointers:new Map(),quality};
    for(let i=0;i<hz*15;i++){
        now=i*(1000/hz)+Math.sin(i*.7)*jitter;
        if(!cadence.begin(p,now))continue;
        flight.push(now);tiers.add(cadence.level);
        assert(cadence.target(p)?.pixels>0||quality==='high');
        cadence.submit(p,now);count++;
    }
    assert.equal(count,cadence.submitted);
    const delta=flight.slice(1).map((t,i)=>t-flight[i]);
    assert(Math.min(...delta)>27);
    cadence.forget();
    assert.equal(pending,null);
    p.playing=false;
    if(quality!=='fast')assert.equal(cadence.target(p),null);
    if(quality==='auto'){
        p.pointers.set(2,{});
        assert(cadence.target(p));p.pointers.clear();
        p.scrubbing=true;assert(cadence.target(p));p.scrubbing=false;
        assert.equal(cadence.target(p),null);
    }
    return {count,level:cadence.level,skips:cadence.skips,tiers:[...tiers]};
}
for(const hz of [30,60,90,120]){
    const cool=study(hz,()=>9,.92,'auto',true);
    assert(cool.count<=300&&cool.count>=220);
    assert(cool.level<=2);
    const fast=study(hz,()=>9,.92);
    assert.equal(fast.count,450);
    assert(fast.level===(hz===30?2:5));
    console.log(hz+' Hz',fast);
}
const mid=study(60,()=>28);
assert.equal(mid.count,450);assert.equal(mid.level,2);
const constrained=study(60,l=>l>=2?61:l===1?29:15);
assert(constrained.skips>0&&constrained.count>=432&&constrained.level===1);
const heavy=study(60,()=>75);
assert.equal(heavy.level,0);
assert(heavy.count>=178&&heavy.count<=182);
const changing=study(60,(l,t)=>t<3500?87:13);
assert(changing.tiers.includes(0)&&changing.level>=2);
const fixed=study(60,()=>52,0,'high');assert.equal(fixed.level,2);
console.log('Restricted',constrained,'heavy',heavy,'recovered',changing);

