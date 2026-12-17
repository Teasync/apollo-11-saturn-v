const $=id=>document.getElementById(id);
const minTime=-60, endTime=15543, initial=-20;
const modes=['Ground','Flyby','Orbit'];
const clamp=(x,a=0,b=1)=>Math.max(a,Math.min(b,x));
const chapterData=[
    [-60,'Terminal countdown','LC-39A, Kennedy Space Center'],
    [-30,'Intertank arm','S-IC · Lower arm swings clear'],
    [-16.968,'Guidance release','Reference platform aligned'],
    [-16.2,'Forward arm','S-IC · Forward arm swings clear'],
    [-8.9,'Ignition sequence','F-1 start command'],
    [-6.4,'Center engine start','S-IC · Start solenoid energized'],
    [-3.36,'Engine ignition','S-IC · Chamber pressure rising'],
    [-1.6,'Engines ready','All five F-1 engines at thrust'],
    [0,'Liftoff','16 July 1969 · 13:32 UTC','Liftoff'],
    [.3,'First motion','Hold-down arms release'], 
    [1.7,'Tower avoidance','Yaw maneuver'],
    [10.8,'Tower clearance','Launch complex 39A'],
    [13.2,'Pitch and roll','Turning to flight azimuth'],
    [31.1,'Roll complete','Flight azimuth 72.06°'],
    [66.3,'Transonic flight','Mach 1'],
    [83,'Maximum dynamic pressure','Max Q · 35.2 kPa','Max Q'],
    [135.2,'Center engine cutoff','S-IC · Four engines running'],
    [161.63,'First-stage cutoff','S-IC · Outboard engines'],
    [162.3,'First-stage separation','S-IC / S-II','S-IC sep.'],
    [164,'Second-stage ignition','S-II · Five J-2 engines'],
    [192.3,'Interstage separation','S-II aft skirt release'],
    [197.9,'Escape tower jettison','Boost protective cover released'],
    [204.1,'Guided ascent','S-II · Iterative guidance'],
    [269.1,'First-stage apogee','S-IC · Ballistic flight'],
    [460.62,'Center engine cutoff','S-II · Four engines running'],
    [498,'Mixture ratio shift','S-II · Low ratio'], 
    [543.7,'First-stage impact','S-IC · Atlantic Ocean'],
    [548.22,'Second-stage cutoff','S-II · Outboard engines'],
    [549,'Second-stage separation','S-II / S-IVB','S-II sep.'],
    [552.2,'Third-stage ignition','S-IVB · First burn'],
    [561,'Ullage motor jettison','S-IVB · Ascent continues'],
    [699.33,'Third-stage cutoff','S-IVB · First burn complete'],
    [709.33,'Parking orbit','Earth orbit · 88.18 min period','Earth orbit'],
    [1213.7,'Second-stage impact','S-II · Atlantic Ocean'],
    [2603,'Orbital sunset','Earth orbit · Sun disappearing behind the limb','',[.795,-.086,1.178]],
    [4861,'Orbital sunrise','Earth orbit · Dawn over the Pacific','',[-1.608,-.087,1.135]],
    [9278.2,'Restart preparation','S-IVB · Orbital coast'],
    [9848.2,'Restart command','S-IVB · Propellant settling'],
    [9856.2,'Translunar burn','S-IVB · J-2 restart','TLI burn'],
    [9974.4,'Mixture ratio shift','S-IVB · Second burn'], 
    [10111,'Sunrise during TLI','S-IVB · Second burn','',[-2.061,-.117,1.512]],
    [10203.03,'Injection cutoff','S-IVB · Second burn complete'],
    [10213.03,'Translunar injection','Earth departure trajectory'],
    [11103.9,'Attitude maneuver','Aligning for transposition'],
    [11360,'Attitude hold','S-IVB · Ready for separation'],
    [11824.6,'Spacecraft separation','Columbia · Adapter panels released','CSM sep.'],
    [11831.7,'Separation burn cutoff','Columbia · Coast'],
    [11844.6,'Turnaround','Columbia · 180° pitch'],
    [11978.6,'Docking approach','Closing on Eagle'],
    [12243.1,'Docking','Columbia and Eagle','Docking'],
    [15419.1,'Lunar module extraction','Columbia and Eagle · S-IVB release','Extraction'],
    [15543,'Translunar coast','End of simulation']
];
// More distance per second where the crew and launch vehicle are busiest.
// Invertible mapping with exact event anchors. Playback is always clock-linear.
const knots=[[-60,0],[-20,.063],[0,.135],[14,.184],[83,.272],[162.3,.375],[198,.428],[549,.482],
   [709.33,.588],[9856.2,.687],[10213.03,.729],[11824.6,.786],[12243.1,.881],[15419.1,.973],[15543,1]];
function projectTime(value,i=0){
    for(let k=1;k<knots.length;k++){
        const a=knots[k-1],b=knots[k];
        if(value<=b[i])return a[1-i]+clamp((value-a[i])/(b[i]-a[i]))*(b[1-i]-a[1-i]);
    }
    return knots[knots.length-1][1-i];
}
const points=chapterData.map((v,i)=>({at:v[0],title:v[1],note:v[2],text:v[3]||'',pos:projectTime(v[0]),sky:v[4],i}));
const indexAt=t=>Math.max(0,points.findLastIndex(e=>e.at<=t+.000001));
const pad2=x=>String(x).padStart(2,'0');
function formatTime(t,decimals=0,prefix=true){
    const scale=10**decimals;
    const a=Math.floor(Math.abs(t)*scale+.000001),s=Math.floor(a/scale);
    return (prefix?'T':'')+(t<0?'−':prefix?'+':'')+pad2(Math.floor(s/3600))+':'+pad2(Math.floor(s/60)%60)+':'+pad2(s%60)+
        (decimals?'.'+String(a%scale).padStart(decimals,'0'):'');
}
function toTime(s){
    s=s.trim().replace(/[T\s]/gi,'').replace('−','-');
    if(!/^[+-]?(\d{1,3}:){0,2}\d{1,5}(\.\d+)?$/.test(s))return NaN;
    const sign=s[0]==='-'?-1:1;
    return sign*s.replace(/^[-+]/,'').split(':').reduce((t,a)=>60*t+Number(a),0);
}
const targets=['Full mission','S-IC','S-II','Interstage','Escape tower','S-IVB','Columbia','Eagle'];
const targetNames=['Full mission','First stage','Second stage','Aft interstage','Launch escape tower','Third stage','Command and service module','Lunar module'];
const timesOfRelease=[-60,162.3,549,192.3,197.9,15419.1,11824.6,15419.1];
const stageNames=['','S-IC','S-II','','','S-IVB','CSM','LM'];
const views=[
    [['Pad perimeter','356 m'],['Northwest camera','308 m'],['Press site','5.67 km'],['Causeway','6.28 km'],
     ['Service road','158 m'],['VAB roof','5.28 km'],['East camera','914 m'],['Southeast lagoon','1.23 km']],
    [['Tracking','Parallel'],['Close tracking','Detail'],['Wide tracking','Landscape'],['Close pass','Velocity matched'],
     ['Wide pass','Fixed station'],['Fixed flyby','Current path'],['Low overflight','475 m',20],['Transonic pass','7.8 km',66.3],
     ['Max Q pass','13.6 km',83],['Separation pass','66.7 km',162.3],['Upper stage pass','180.2 km',460.62]]
];
const customPass=views[1].length;
const speeds=[.1,.25,.5,1,2,5,10,30,60,120,300,1000];
const phases=[[0,'Countdown'],[.3,'Liftoff'],[13.2,'Powered ascent'],[66.3,'Transonic flight'],[83,'Max Q'],
    [92,'First-stage ascent'],[135.2,'Center engine cutoff'],[161.63,'First-stage cutoff'],[162.3,'Stage separation'],
    [164,'Second-stage ignition'],[180,'Second-stage ascent'],[192.3,'Interstage release'],[197.9,'Escape tower jettison'],
    [207,'Second-stage ascent'],[460.62,'Center engine cutoff'],[482,'Second-stage ascent'],[548.22,'Second-stage cutoff'],
    [549,'Stage separation'],[552.2,'Third-stage ignition'],[567,'Orbital insertion burn'],[699.33,'Third-stage cutoff'],
    [709.33,'Parking orbit'],[9278.2,'Restart preparation'],[9856.2,'Translunar burn'],[10203.03,'Engine cutoff'],[10213.03,'Translunar injection'],
    [10300,'Translunar coast'],[11103.9,'Attitude maneuver'],[11824.6,'Spacecraft separation'],
    [11844.6,'Turnaround'],[11978.6,'Docking approach'],[12243.1,'Docked'],[15419.1,'Lunar module extraction'],[15465,'Translunar coast']];
function phaseName(t){
    if(t<-8.9)return 'Countdown';
    if(t<-6.4)return 'Ignition sequence';
    if(t<-3.36)return 'Engine start';
    if(t<-1.6)return 'Engine ignition';
    if(t<0)return 'Engines ready';
    return phases.findLast(a=>t>=a[0])[1];
}
function placeName(t){
    if(t<13.2)return 'LC-39A, Kennedy Space Center';
    if(t<162.3)return 'S-IC  ·  Saturn V';
    if(t<549)return 'S-II  ·  Saturn V';
    if(t<709.33)return 'S-IVB  ·  First burn';
    if(t<9856.2)return 'Low Earth orbit';
    if(t<10203.03)return 'S-IVB  ·  Second burn';
    if(t<11824.6)return 'Earth departure';
    if(t<12243.1)return 'Columbia  ·  CSM-107';
    return 'Columbia & Eagle';
}
function setText(id,text){
    const el=$(id);
    if(el.textContent!==text)el.textContent=text;
}
const telemetryFormats=new Map();
function formatNumber(v,digits=0){
    let fmt=telemetryFormats.get(digits);
    if(!fmt){
        fmt=new Intl.NumberFormat('en-US',{maximumFractionDigits:digits,minimumFractionDigits:digits});
        telemetryFormats.set(digits,fmt);
    }
    // Keep the sign of a real excursion. Suppress the minus sign when
    // the readout rounds to zero during the first metres of ascent.
    return fmt.format(Math.abs(v)<.5*10**(-digits)?0:v);
}
function optionButton(text,sub,index,selected=false){
    return '<button class="item '+(selected?'selected':'')+'" data-value="'+index+'"><span>'+text+'</span><small>'+sub+'</small></button>';
}
