// Edit decision list on a 24 fps timebase. Mission clocks are in seconds
// from range zero. All the camera tracks drive the same player controls as
// the interactive version. The shutter is centred inside the frame.
const assert=require('node:assert/strict');
const {camera}=require('./capture.cjs');
const fps=24;
const orbit=(focus=0,watch=1)=>[2,0,focus,20,watch];
const ground=preset=>[0,preset,0];
const pass=(preset,time)=>[1,preset,0,time];
// One entry per cut, with in-point in film seconds, MET in and out, then
// [yaw, elevation, zoom, axial shift, roll, lens, lateral shift, exposure].
// The optical data are shutter samples, shutter angle, iris, focus offset
// in metres, optional ice samples. Sky and heat are integrated in HDR.
const shots=[
 [0, 'Cape Kennedy', -32.7,-25.6, orbit(),
    [-.427,.061,1.468,-.068,-.011,1.49,.047,.934],[-.203,.184,1.041,-.006,.004,1.33,.009,.987],[19,180,5.6]],
 [4, 'Cryogenic vents', -20.73,-13.86, orbit(),
    [.652,.252,.319,.35,.018,1.51,-.014,1.045],[.382,.162,.299,.338,.0,1.32,-.028,1.017],[22,180,4,-3.3]],
 [7, 'Nose cover', -9.45,-8.075, orbit(4),
    [.777,.074,.089,.484,-.033,3.22,.006,.988],[.934,.129,.156,.463,.016,2.768,-.021,.957],[42,107,3.45,-.072]],
 [9.75, 'Count', -7.25,-5.5, ground(0),
    [0,.0007,.907,0,0,1,0,.92],[0,.003,.857,0,0,1,0,.92],[18,180,5.6]],
 [11.5, 'F-1 start', -5.5,-2.375, orbit(),
    [.226,.117,.201,-.422,0,1.198,0,.95],[.203,.094,.161,-.431,0,1.17,0,.834],[19,147,5.1,-4.3,2]],
 [14.625, 'Liftoff', -2.375,1.375, ground(6),
    [0,0,1.045,0,0,1,0,.92],null,[18,168,5.6,0,1]],
 [18.375, 'First motion', 1.375,3.875, orbit(),
    [-.118,.247,.414,-.326,.001,1.27,.042,.819],[-.052,.157,.466,-.301,.003,1.16,.034,.818],[19,150,4.3,-3.6,3]],
 [20.875, 'Lagoon', 3.875,6.25, ground(7),
    [0,0,1.056,0,0,1,0,.889],null,[19,163,5.6,0,1]],
 [23.25, 'Frost', 6.25,6.345, orbit(),
    [-.537,-.073,.0436,-.506,-.029,1.536,.002,.421],[-.581,-.104,.045,-.503,-.016,1.551,-.004,.441],[22,148,4.3,-4.62,1]],
 [25.5, 'Clearing the tower', 8.5,11.5, orbit(),
    [.047,-.012,1.026,-.096,.015,1.164,.014,.859],[.189,.192,1.343,-.16,.019,1.064,.037,.914],[17,158,4.9,0,2]],
 [28.5, 'Press site', 11.5,14., ground(2),
    [0,0,.852,0,0,1,0,.938],[0,0,.799,0,0,1,0,.919],[18,170,6,0,1]],
 [31, 'Flypast', 18.02,21.74, pass(5,20.16),
    [.664,-.009,1.022,.009,-.07,1,0,.937],[.711,-.009,1.04,.011,-.027,1,0,.975],[27,118,5.6]],
 [34.25, 'Pitch and roll', 23.32,35.8, orbit(),
    [.16,.163,1.116,-.074,.024,1.16,-.026,.923],[.061,.217,1.213,-.076,-.011,1.13,-.05,.964],[28,148,4.9]],
 [37.75, 'From the causeway', 62.434,65.119, ground(3),
    [.000643,-.00108,.287,0,.016,1,0,.941],[-.000507,-.001745,.219,0,.004,1,0,.964],[35,69,5.6]],
 [40, 'Sound barrier', 65.119,70.385, orbit(),
    [.092,.067,.199,.069,.043,1.583,.009,.982],[-.142,-.138,.269,.091,-.064,1.747,.012,.961],[25,98,4.9]],
 [42.75, 'Maximum dynamic pressure', 79.2,86.86, orbit(),
    [.247,.554,1.389,-.112,.102,1.57,.031,.949],[.082,.272,1.17,-.014,.02,1.34,.02,.941],[17,166,5.1]],
 [45.25, 'Plume expansion', 114.65,134.706, orbit(),
    [-.437,.124,.863,-.142,-.034,1.29,.054,1.052],[-.658,.015,.724,-.176,-.058,1.41,.018,1.092],[20,96,5.6]],
 [48, 'Center engine cutoff', 134.731,155.16, orbit(1,0),
    [-.407,-.334,3.126,-1.349,-.012,1.68,.079,1.067],[-.276,-.366,3.747,-1.943,.034,1.622,.043,1.246],[22,103,4.7]],
 [51, 'Staging and S-II ignition', 160.663,166.278, orbit(),
    [-.794,-.411,.657,-.175,-.226,1.474,.012,1.057],[-.138,.041,.785,-.01,-.039,1.402,.01,1.011],[19,152,5.1]],
 [56.5, 'The spent S-IC', 166.43,174.9, orbit(1,0),
    [-1.115,-.508,1.121,0,-.069,1.141],[-1.389,-.49,1.341,0,-.022,1.111],[25,126,4.4]],
 [59.5, 'Interstage', 191.82,194.71, orbit(),
    [-.176,-.106,.251,-.462,-.091,1.356],[-.57,-.034,.417,-.48,-.049,1.32],[20,150,5.1]],
 [62.5, 'Escape tower', 197.52,199.31, orbit(),
    [.224,.09,.463,.428,-.048,1.183],[.132,.015,.736,.471,-.021,1.12],[34,87,5.7]],
 [65.25, 'Second stage', 316.5,345.74, orbit(2),
    [-1.198,-.397,.546,-.051,.017,1.419],[-1.483,-.142,.637,.033,.243,1.338],[20,144,4]],
 [68, 'S-II separation and S-IVB ignition', 547.57,553.91, orbit(),
    [-.133,.186,.836,-.072,-.075,1.13],[-.25,.051,1.015,.002,-.036,1.061],[19,157,4.9]],
 [73.5, 'Ullage motor jettison', 559.89,562.63, orbit(5),
    [-1.456,-.213,.311,-.376,-.182,1.464,.047,1.11],[-1.852,-.317,.475,-.419,.015,1.264,.001,1.069],[22,152,4.6]],
 [76, 'Cutoff', 697.214,701.37, orbit(),
    [-.602,-.194,.697,-.099,-.149,1.146],[-.496,-.134,.844,-.072,-.081,1.115],[17,174,4.8]],
 [79, 'Parking orbit', 712.3,748.5, orbit(),
    [.413,.153,.873,0,.058,1.067,-.014,1.01],[.914,.094,1.272,0,.143,1.137,-.038,1.038],[18,117,5.6]],
 [82, 'Orbital sunrise', 4861.4,4883.9, orbit(),
    [-1.591,-.091,1.15,0,-.057,1.037],[-1.628,-.082,1.128,0,-.015,1.014],[18,165,4.1]],
 [86, 'Restart', 9855.17,9860.88, orbit(),
    [-.829,-.108,.658,-.143,.043,1.29],[-.47,-.081,.726,-.088,-.018,1.217],[16,171,4.3]],
 [90, 'Translunar injection', 10199.47,10213.77, orbit(),
    [-.837,-.101,1.046,-.11,-.031,1.293],[-1.071,-.032,1.179,-.074,-.043,1.255],[16,169,4]],
 [93.5, 'Adapter release', 11823.49,11832.34, orbit(),
    [.211,-.152,.804,0,-.057,1.107],[.037,-.19,.843,0,.018,1.076],[21,143,4.7]],
 [97.75, 'Transposition', 11863.33,11982.21, orbit(6),
    [-.301,-.275,1.074,0,-.26,1.211],[-.142,-.158,1.241,0,-.081,1.189],[24,143,5.4]],
 [101.5, 'Eagle in the adapter', 12001.7,12054.13, orbit(7),
    [3.546,-.903,.745,.381,-.358,1.61],[3.582,-.844,.569,.381,-.296,1.978],[18,171,4.2,-.82]],
 [104, 'Approach', 12174.,12232.4, orbit(),
    [.147,-.101,.939,0,.169,1.125],[-.08,-.231,.85,0,.423,1.074],[16,159,4.1]],
 [107, 'Docking', 12233.27,12255.16, orbit(6),
    [.011,-.264,.24,.493,-1.305,1.582],[-.082,-.214,.187,.507,-1.324,1.405],[20,170,4.15,-.43]],
 [111, 'Extraction', 15417.95,15437.65, orbit(7),
    [2.396,-.454,1.095,.042,-1.288,1.148],[2.363,-.856,1.302,.164,-1.361,1.073],[20,147,4.7]],
 [115, 'Columbia and Eagle', 15478.2,15542.98, orbit(),
    [.021,-.062,.978,0,.722,1.061],[.344,.121,1.685,0,.437,1.276],[21,180,4.6]]
];
const duration=120,frames=duration*fps;
const edit=shots.map(([inPoint,name,t0,t1,camera,key,last,settings],id)=>{
    const start=inPoint*fps,end=(shots[id+1]?.[0]??duration)*fps;
    const length=end-start;
    assert(Number.isInteger(start)&&length>0&&t1>t0);
    const [mode,preset,focus,passTime=20,watch=1]=camera;
    const [samples,angle,iris,offset=0,ice=2]=settings;
    const lens={iris,focus:offset,ice,height:.025};
    return {start,end,length,name,id,t0,t1,mode,preset,focus,passTime,watch,
        a:key,b:last||key,samples,angle,lens,rate:(t1-t0)*fps/length};
});
assert(edit[0].start===0&&edit.at(-1).end===2880);
function at(frame){
    if(!(frame>=0&&frame<frames))throw new Error('Frame outside edit');
    return edit.findLast(s=>s.start<=frame);
}
function track(s,precise){
    const u=Math.max(0,Math.min(1,(precise-s.start)/s.length));
    // Give inboard cutoff time to register before accelerating through
    // the remaining climb. The integrated smoothstep has continuous speed
    // and zero acceleration at both ends.
    const span=s.name==='Center engine cutoff'?u*(.077+.923*u*u*(2-u)):u;
    const t=s.t0+(s.t1-s.t0)*span;
    // Each cut has head and tail motion. This avoids a stop at every edit.
    const w=u*(.69+.31*u*(3-2*u));
    const key=(i,fallback=0)=>(s.a[i]??fallback)*(1-w)+(s.b[i]??fallback)*w;
    return camera({0:t,4:s.mode,5:s.preset,6:s.focus,7:key(0),8:key(1),
        9:key(2,1),10:key(6),11:key(3),12:s.passTime,18:key(7,1),
        14:s.mode===0?.789:.55,21:key(4),22:key(5,1),23:s.watch});
}
function view(frame,offset=0){
    const s=at(frame);
    return track(s,frame+.5+offset*s.angle/360);
}
if(require.main===module){
    console.log(edit.length,'shots,',frames,'frames,',edit.reduce((n,s)=>n+s.length*s.samples,0),'exposures');
    for(const s of edit)console.log(String(s.id).padStart(2,'0'),s.start,s.end,s.name,s.rate.toFixed(3)+'x');
}
module.exports={edit,at,track,view,duration,frames,fps};
