// Paused physical exposures. All durations are in mission seconds, independent
// of playback speed, the direction of travel and the time the GPU takes.
const shutterStops=[[0,'Auto'],[-1,'Freeze'],[1000,'1/1000 s'],[250,'1/250 s'],[96,'1/96 s'],[48,'1/48 s']];
const pupilStops=[[0,'Auto'],...[2.8,4,5.6,8,11,16].map(v=>[v,'ƒ/'+v])];
function shutterWindow(p){
    if(p.playing||p.scrubbing||!p.gpu.hdr||
       (p.quality!=='high'&&p.quality!=='cinema'&&!(p.pacing&&p.quality==='auto')))return 0;
    const reciprocal=p.shutter||(p.quality==='cinema'?48:-1);
    if(reciprocal<0)return 0;
    return Math.max(0,Math.min(.5/reciprocal,p.time-minTime,endTime-p.time));
}
// Estimate how much a tracking camera turns, how far the subject moves on
// the film plane, and the change in its apparent scale. A fixed tripod,
// orbit and flyby have very different relationships to ground speed.
function shutterTravel(a,b,height){
    const tan=Math.max(.000001,.5*(a[3]+b[3]));
    const delta=i=>Math.hypot(a[i]-b[i],a[i+1]-b[i+1],a[i+2]-b[i+2]);
    const dot=(q,i)=>q[60]*q[i]+q[61]*q[i+1]+q[62]*q[i+2];
    const center=(q,i)=>dot(q,i)/Math.max(.001,q[3]*q[59]);
    const scale=q=>q[59]*q[3];
    const growth=Math.abs(Math.log(Math.max(.001,scale(a))/Math.max(.001,scale(b))));
    const travel=Math.hypot(center(a,0)-center(b,0),center(a,4)-center(b,4));
    // Allow the background to streak across a tracking shot. The moving
    // outline of the subject has a tighter limit.
    return .5*height*Math.max(travel,growth,.4*delta(8)/tan,.67*delta(4));
}
// Meter selected mesh vertices at shutter open and close. The index of
// a vertex is stable even when a different stage leaves the frustum.
// A rotating part, departing cover or tumbling sheet of frost can move
// independently of the camera's aim. Match the latter by particle ID.
function meterPoints(d,count){
    const f=d.frame,view=new Map();
    function put(key,x,y,z){
        const w=f[8]*x+f[9]*y+f[10]*z;
        if(w<=f[56])return;
        const u=(f[0]*x+f[1]*y+f[2]*z)/(w*f[3]);
        const v=(f[4]*x+f[5]*y+f[6]*z)/(w*f[3]);
        if(Math.abs(u)>f[7]*1.12||Math.abs(v)>1.12)return;
        view.set(key,[u,v]);
    }
    const index=new Uint32Array(d.memory,d.e.getIndices(),d.e.indexCount());
    const xyz=new Float32Array(d.memory,d.e.getVertices(),d.e.vertexBytes()/4);
    for(let i=0;i<count;i++){
        const k=i*20,part=d.draws[k+19];
        // Vehicle components have unique meshes. Ground structures, e.g.
        // the pad support arms, can have many instances of one mesh.
        if(part<1||part>13||!(d.draws[k+18]&1))continue;
        const m=d.matrices[i],begin=d.draws[k+16],size=d.draws[k+17];
        for(let j=0;j<Math.min(96,size);j++){
            const v=index[begin+Math.floor((j+.5)*size/Math.min(96,size))];
            const x=xyz[10*v],y=xyz[10*v+1],z=xyz[10*v+2];
            put(v,m[12]+m[0]*x+m[4]*y+m[8]*z,
                m[13]+m[1]*x+m[5]*y+m[9]*z,m[14]+m[2]*x+m[6]*y+m[10]*z);
        }
    }
    const t=d.ctrl[0];
    if(t>-3.35&&t<17.45||t>11824.5&&t<12736.7){
        const n=d.e.prepareIce(0);
        const flake=new Float32Array(d.memory,d.e.getIce(),12*n);
        for(let i=0;i<flake.length;i+=12){
            const id=flake[i+4];
            if(n>4096&&(Math.floor(id)&7))continue;
            put(-id,flake[i],flake[i+1],flake[i+2]);
        }
    }
    return view;
}
function outlineSpeed(a,b,height){
    const craft=[],shards=[];
    for(const [id,[x,y]] of a){
        const q=b.get(id);
        if(q)(id<0?shards:craft).push(.5*height*Math.hypot(x-q[0],y-q[1]));
    }
    // Trim extreme excursions, including ice passing straight across the
    // lens. The fragment pass already uses three independent time bins.
    const speed=list=>list.length?list.sort((x,y)=>x-y)[Math.floor(.93*list.length)]:0;
    return Math.max(speed(craft),speed(shards)/3);
}
function exposureTime(d,s){
    if(!s.window)return 0;
    const center=s.control[0],before=d.frame.slice(),count=d.count;
    try{
        const sample=sign=>{
            d.ctrl[0]=center+sign*s.window;
            const n=d.e.sample();
            if(d.state[6]!==s.readings[6])return null;
            return {frame:d.frame.slice(),points:s.shutter>0?null:meterPoints(d,n)};
        };
        const a=sample(-1),b=sample(1);
        // At the very end of a discarded stage's trajectory there is no
        // matching subject beyond impact. Never blend two different views.
        if(!a||!b)return 0;
        if(s.shutter>0)return 2*s.window;
        const movement=Math.max(shutterTravel(a.frame,b.frame,d.h),outlineSpeed(a.points,b.points,d.h));
        const pixels=Math.min(s.n*.69,Math.max(4.5,d.h*.0087));
        return 2*s.window*Math.min(1,pixels/Math.max(.001,movement));
    }finally{
        d.ctrl[0]=center;
        d.state.set(s.readings);
        d.frame.set(before);
        d.count=count;
    }
}
// Use the film camera's equal-area pupil and low-discrepancy pixel samples.
// Time advances monotonically to reuse the two adjacent flow recordings.
// Each exposure has zero mean displacement on the gate and at the pupil.
const shutterPatterns=new Map();
function opticalPattern(n){
    if(shutterPatterns.has(n))return shutterPatterns.get(n);
    const order=base=>{
        const radical=i=>{
            let value=0,divisor=base;
            for(i++;i;i=Math.floor(i/base),divisor*=base)value+=(i%base)/divisor;
            return value;
        };
        const sorted=Array.from({length:n},(_,i)=>i).sort((a,b)=>radical(a)-radical(b));
        return sorted.map((_,i)=>(sorted.indexOf(i)+.5)/n-.5);
    };
    const x=order(2),y=order(3);
    const samples=Array.from({length:n},(_,i)=>{
        const angle=i*2.399963229728653,r=Math.sqrt(((i*7)%n+.5)/n);
        return {x:x[i],y:y[i],lx:r*Math.cos(angle),ly:r*Math.sin(angle)};
    });
    for(const k of ['lx','ly']){
        const avg=samples.reduce((a,v)=>a+v[k],0)/n;
        for(const v of samples)v[k]-=avg;
    }
    shutterPatterns.set(n,samples);
    return samples;
}
function stillRay(s){
    const {i,n}=s;
    if(n>16||s.window>0)return opticalPattern(n)[i];
    // Paired aperture rays for the fast, instantaneous preview.
    const j=i>>1,a=j*2.399963229728653;
    const radius=(i%2?-1:1)*Math.sqrt((j*2+1)/n);
    const row=n===4?[1,3,0,2][i]:[5,13,1,9,7,15,3,11,4,12,0,8,6,14,2,10][i];
    return {x:(i+.5)/n-.5,y:(row+.5)/n-.5,lx:radius*Math.cos(a),ly:radius*Math.sin(a)};
}
