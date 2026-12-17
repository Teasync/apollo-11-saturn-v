// Directed playback, entirely within the same live simulation. Each cut
// [start MET, viewing seconds, camera, first framing, last framing] has an
// invertible clock. Frame keys are [yaw, elevation, zoom, pan, roll, lens ratio].
const orbitShot=(focus=0)=>[2,0,focus];
const groundShot=preset=>[0,preset,0];
const flybyShot=(preset,pass)=>[1,preset,0,pass];
const reel=[
    [-34,9,orbitShot(),[-.31,-.053,1.27],[-.024,.007,1.014]],
    [-25,8,orbitShot(),[.531,.215,.358,.256],[.094,.113,.317,.267]],
    [-17,6.5,groundShot(2),[0,0,1.33],[0,0,.983]],
    [-10.5,3,orbitShot(4),[.799,.063,.091,.482,-.034,2.6],[.944,.128,.194,.459,.01,2.011]],
    [-7.5,5.5,orbitShot(),[-.13,.18,.276,-.391],[.051,.169,.258,-.397]],
    [-2,5,groundShot(6),[0,0,1.14]],
    [3,3.5,groundShot(7),[0,0,1.047]],
    [6.5,2.5,orbitShot(),[-.048,-.037,1.07],[.03,.101,1.144]],
    [9,4,orbitShot(),[.095,-.147,.295,-.402],[.21,-.069,.372,-.424]],
    [13,5,groundShot(2),[0,0,.917],[0,0,.827]],
    [18,7,flybyShot(5,20),[.74,0,.776]],
    [22,10,orbitShot(),[.186,.09,1.094],[-.072,.23,1.256]],
    [54,5,orbitShot(),[.216,-.048,.502,.182],[.021,.014,.465,.163]],
    [62.5,7,orbitShot(),[.086,.087,.309,.115,.041,1.584],[-.082,-.092,.428,.074,-.024,1.716]],
    [69.6,6,flybyShot(5,71.05),[-.085,0,1.23]],
    [72.9,8,orbitShot(),[-.118,.08,.742],[-.218,.097,.834]],
    [86,9,orbitShot(),[.148,.401,1.26],[.023,.11,1.122]],
    [114.65,9,orbitShot(),[-.437,.124,.863,-.142,-.034,1.29],[-.658,.015,.724,-.176,-.058,1.41]],
    [131,7,orbitShot(),[-.448,.015,.467,-.362],[-.652,-.122,.526,-.374]],
    [141,6,orbitShot(1),[-.39,-.334,3.126,-1.349,-.012,1.68],[-.27,-.366,3.747,-1.943,.034,1.622]],
    [160.8,12,orbitShot(),[-.794,-.411,.657,-.175,-.226,1.474],[-.138,.041,.785,-.01,-.039,1.402]],
    [166.8,8,orbitShot(1),[.134,0,1.183],[.017,.16,1.472]],
    [182.8,5,orbitShot(),[-.093,.119,.923],[.053,.023,.855]],
    [191.8,8,orbitShot(),[.252,-.218,.451,-.337],[.086,-.107,.54,-.34]],
    [195.8,4,orbitShot(),[.126,.172,.946],[.038,.099,.923]],
    [197.8,7,orbitShot(),[.178,.069,.346,.432],[.045,.088,.544,.487]],
    [199.2,6,orbitShot(),[-.433,.062,1.18],[-.16,.193,1.16]],
    [230,7,orbitShot(1),[.31,.801,1.01],[-.304,.549,1.18]],
    [300,8,orbitShot(),[-.59,.214,1.079],[.201,.256,1.128]],
    [428,7,orbitShot(2),[-1.198,-.397,.546,-.051,.017,1.419],[-1.483,-.142,.637,.033,.243,1.338]],
    [498,6,orbitShot(),[.199,.521,1.23],[.066,.193,1.021]],
    [547.6,13,orbitShot(),[-.139,.195,.79],[-.244,.041,.992]],
    [554.1,7,orbitShot(2),[.032,.042,1.25],[.005,.215,1.709]],
    [560.2,5,orbitShot(5),[-1.456,-.213,.311,-.376,-.182,1.464],[-1.852,-.317,.475,-.419,.015,1.264]],
    [565.6,9,orbitShot(),[.114,.075,.891],[-.238,.195,1.067]],
    [695,7,orbitShot(),[-.541,-.213,.689,-.121],[-.281,-.109,.79,-.123]],
    [709,13,orbitShot(),[.413,.153,.873,0,.058,1.067],[.914,.094,1.272,0,.143,1.137]],
    [2399,7,orbitShot(),[.144,.218,1.307],[.185,.143,1.194]],
    [2603,7,orbitShot(),[.784,-.081,1.283],[.857,-.103,1.053]],
    [2639,16,orbitShot(),[.14,-.372,1.198],[-.18,-.186,1.269]],
    [4855,12,orbitShot(),[-1.572,-.132,1.143],[-1.654,-.064,1.083]],
    [4894,6,orbitShot(),[.1,-.317,.926],[.058,-.231,1.154]],
    [5480,17,orbitShot(),[-.387,-.081,1.186],[.245,.021,1.3]],
    [9305,6,orbitShot(),[.191,.124,1.04],[-.18,-.092,.938]],
    [9853.2,8,orbitShot(),[-.628,-.113,.737,-.19],[-.224,-.065,.812,-.103]],
    [9869.2,11,orbitShot(),[-.144,.099,1.138],[.271,.198,1.28]],
    [10106,7,orbitShot(),[-2.118,-.081,1.067],[-2.218,-.164,1.483]],
    [10127,6,orbitShot(),[.256,.078,1.252],[.377,.223,1.129]],
    [10199.2,7,orbitShot(),[-.451,-.246,.794,-.123],[-.193,-.191,.915,-.08]],
    [10213.2,11,orbitShot(),[.01,.147,1.187],[.082,.217,1.332]],
    [11103.9,10,orbitShot(),[.036,-.055,1.147],[.238,.03,.992]],
    [11822.1,11,orbitShot(),[.218,-.13,.79],[.012,-.202,.842]],
    [11833.1,7,orbitShot(6),[.039,-.76,1.1],[.337,-.612,1.17]],
    [11882.1,12,orbitShot(6),[-.241,-.247,1.145,0,-.231],[-.054,-.157,1.13,0,-.036]],
    [11978.1,5,orbitShot(),[.168,-.094,.949,0,.275],[.068,-.043,.88,0,.317]],
    // Eagle from the direction of Columbia, based on AS11-36-5313.
    [12016.1,7,orbitShot(7),[3.5675,-.8931,.78,.381,-.371,1.57],[3.5698,-.8422,.52,.381,-.331,2.13]],
    [12074.1,6,orbitShot(6),[.48,-.651,1.17,0,-.27],[.009,-.398,1.13,0,-.19]],
    [12128.1,9,orbitShot(),[.069,-.118,.974,0,.233],[-.162,-.234,.907,0,.397]],
    [12227.1,5,orbitShot(6),[.316,-.536,.612,.36,.66],[.149,-.421,.51,.414,.85]],
    [12235.5,10,orbitShot(6),[.011,-.264,.24,.493,-1.305,1.582],[-.082,-.214,.187,.507,-1.324,1.405]],
    [12252.4,10,orbitShot(),[-.061,-.258,1.031,0,.44],[.28,-.417,1.208,0,.817]],
    [15417.1,11,orbitShot(7),[2.3932,-.4067,1.0545,.0127,-1.2843],[2.377,-.8348,1.2462,.1714,-1.2887]],
    [15439.1,8,orbitShot(5),[-.213,.323,1.072],[-.071,.109,1.213]],
    [15479.1,10,orbitShot(),[.06,-.039,1.03,0,.713],[.459,.09,1.742,0,.481]]
];
let reelLength=0;
const cuts=reel.map(([t,duration,camera,start,finish],i)=>{
    const until=reel[i+1]?.[0]??endTime;
    const at=reelLength;reelLength+=duration;
    return {t,at,duration,camera,start,finish:finish||start,scale:(until-t)/duration};
});
const reelDuration=Math.floor(reelLength/60)+' min '+(reelLength%60)+' s';
function reelCut(t){return cuts.findLast(s=>s.t<=t)||cuts[0]}
function reelAdvance(t,elapsed){
    const current=reelCut(t);
    const u=clamp(current.at+(t-current.t)/current.scale+elapsed,0,reelLength);
    const next=cuts.findLast(q=>q.at<=u);
    return u===reelLength?endTime:next.t+(u-next.at)*next.scale;
}
function reelFrame(t){
    const shot=reelCut(t);
    const [mode,preset,focus,pass=20]=shot.camera;
    let w=clamp((t-shot.t)/(shot.duration*shot.scale));
    w=.5*w+.5*w*w*(3-2*w);
    const key=(i,def=0)=>(shot.start[i]??def)*(1-w)+(shot.finish[i]??def)*w;
    return {shot,mode,preset,focus,pass,yaw:key(0),el:key(1),zoom:key(2,1),pan:key(3),roll:key(4),lens:key(5,1)};
}
Object.assign(FlightPlayer.prototype,{
    toggleReel(){
        this.closeMenu();
        if(this.directed){this.leaveReel();return;}
        this.transition();
        releaseFilmCamera(this);
        this.directed=true;this.lastCut=null;this.skyShot=null;
        this.time=cuts[0].t;
        this.applyShot();
        this.setPlayback(true,1);
        this.toast('Highlights · '+reelDuration+' · Move the camera to take control');
    },
    leaveReel(){
        if(!this.directed)return;
        this.directed=false;this.lastCut=null;
        this.rate=1;
        this.t0=performance.now();
        this.controlsState();
        this.forceAudio=true;
    },
    applyShot(){
        const {shot,mode,preset,focus,pass,yaw,el,zoom,pan,roll,lens}=reelFrame(this.time);
        const change=shot!==this.lastCut;
        if(change&&this.lastCut&&!this.scrubbing&&this.playing)this.transition();
        this.lastCut=shot;this.rate=shot.scale;
        this.mode=mode;this.presets[mode]=preset;this.impactCamera=false;this.focus=focus;
        const c=this.c;
        c[7]=yaw;c[8]=el;c[9]=zoom;c[10]=0;c[11]=pan;c[12]=pass;c[15]=1;c[21]=roll;c[22]=lens;
        if(change)this.controlsState();
    },
    saveFrame(){
        this.closeMenu();
        if(this.needsRender||!this.still)this.draw();
        const s=this.still;
        if(s&&s.i<s.n){
            s.save=true;s.at=0;
            this.toast('Finishing camera exposure…');
            return;
        }
        if(s)this.gpu.develop(this.gpu.negative);
        this.downloadStill();
    },
    downloadStill(){
        const name='Apollo-11_'+formatTime(this.time,2).replaceAll(':','-').replace('−','-')+'.png';
        this.canvas.toBlob(blob=>{
            if(!blob){this.toast('Image capture unavailable');return;}
            const a=document.createElement('a');
            a.href=URL.createObjectURL(blob);
            a.download=name;a.click();
            setTimeout(()=>URL.revokeObjectURL(a.href),30000);
            this.toast('Saved camera view');
        },'image/png');
    }
});
