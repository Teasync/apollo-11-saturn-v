'use strict';
(()=>{
/*CLOCK*/
const stream=/*STREAM*/;
const $=name=>document.getElementById(name);
const dialog=$('theater'),video=$('movie');
const portrait=matchMedia('(orientation: portrait)');
const button=$('playFilm'),chapters=$('chapters'),select=$('filmSelect');
const url=p=>stream.base+p;
const managed=globalThis.MediaSource;
let exterior=false;
const pad=n=>String(n).padStart(2,'0');
let playSession=null,dimTimer,loadingTimer,caption=-1,ready=false;
let index=-1,previousChapter=-1;
function met(t){
    const sec=Math.floor(Math.abs(t)*100+.5);
    return 'T'+(t<0?'−':'+')+pad(Math.floor(sec/360000))+':'+pad(Math.floor(sec/6000)%60)+':'+
           pad(Math.floor(sec/100)%60)+'.'+pad(sec%100);
}
function show(time,actual=false){
    const n=Math.min(stream.frames-1,Math.max(0,(actual?Math.round:Math.floor)(time*stream.fps+.0001)));
    if(n===index||!Number.isFinite(n))return;
    const shot=filmClock.at(n);
    const chapter=stream.chapters.findLastIndex(c=>c.time<=(n+.01)/stream.fps);
    if(index<0||filmClock.at(index).id!==shot.id)$('cutTitle').textContent=stream.titles[shot.id];
    $('missionStamp').textContent=met(filmClock.view(n)[0]);
    $('phone3D').href=$('jump3D').href='flight.html?frame='+n+'&via=film';
    if(previousChapter!==chapter){
        previousChapter=chapter;
        select.selectedIndex=chapter;
        Array.from(chapters.children).forEach((node,i)=>node.setAttribute('aria-current',String(i===chapter)));
    }
    index=n;
}
function observeFrame(session){
    // Only the portrait transport shows the live mission clock. Let the
    // video element present landscape playback without waking JS per frame.
    if(!session||!video.requestVideoFrameCallback||session.frame!=null||
       video.paused||document.hidden||!portrait.matches)return;
    session.frame=video.requestVideoFrameCallback((now,metadata)=>{
        session.frame=null;
        if(session!==playSession)return;
        // WebKit may deliver a queued frame from before a paused seek
        // after seeked. Never let it undo the selected mission time.
        if(video.paused||video.seeking)show(video.currentTime);
        else show(metadata.mediaTime,true);
        observeFrame(session);
    });
}
function updateClock(){
    if(!ready||!playSession)return;
    if(!document.hidden)show(video.currentTime);
    observeFrame(playSession);
}
portrait.addEventListener('change',updateClock);
document.addEventListener('visibilitychange',updateClock);
function reveal(){
    dialog.classList.remove('dim');
    clearTimeout(dimTimer);
    if(!video.paused)dimTimer=setTimeout(()=>{
        if(video.paused)return;
        if(document.activeElement===dialog.querySelector('#closeFilm'))document.activeElement.blur();
        dialog.classList.add('dim');
    },2300);
}
function buffering(active){
    clearTimeout(loadingTimer);
    if(active)loadingTimer=setTimeout(()=>{if(dialog.open&&$('filmProblem').hidden)$('filmBuffer').hidden=false},470);
    else $('filmBuffer').hidden=true;
}
function clear(){
    const session=playSession;
    playSession=null;ready=false;
    buffering(false);
    if(session){
        if(session.frame!=null)video.cancelVideoFrameCallback(session.frame);
        session.stop.abort();
        if(session.cleanup)session.cleanup();
    }
    video.pause();
    video.removeAttribute('src');video.load();
    if(session?.object)URL.revokeObjectURL(session.object);
    index=previousChapter=-1;
}
/*TRANSFER*/
async function read(session,file,signal=session.stop.signal){
    const original=await checkedFetch(url(file.url),file,signal);
    if(!session.exterior)return original;
    // On MSE and Blob transports keep the pictures exactly as encoded.
    // Graft the verified alternative header and AAC onto the same video.
    const data=stream.soundtrack.data;
    session.soundData??=checkedFetch(url(data.url),data,session.stop.signal);
    const bytes=await session.soundData;
    const [start,end,head,a,b]=file.exterior;
    const result=new Uint8Array(end-start+b-a);
    result.set(bytes.subarray(start,start+head));
    result.set(original.subarray(a,b),head);
    result.set(bytes.subarray(start+head,end),head+b-a);
    return result;
}
function play(){
    video.play().catch(err=>{
        if(err.name==='NotAllowedError'){if(!video.readyState)video.load();buffering(false);reveal()}
    });
}
function failed(session,error){
    if(session!==playSession)return;
    const t=video.currentTime||session.time;
    const playNow=!video.paused;
    if(session.mode!=='file'){
        console.warn('Streaming unavailable. Preparing a local copy.',error);
        start(t,'file',playNow);
        return;
    }
    buffering(false);
    $('filmProblem').hidden=false;
    reveal();
}
async function fileSource(session){
    $('filmBuffer').textContent='Preparing film…';
    const {segments:fragments,init}=stream;
    const parts=[await read(session,init)];
    for(let j=0;j<fragments.length;j++){
        parts.push(await read(session,fragments[j]));
        if(playSession!==session)return;
        $('filmBuffer').textContent='Preparing film  '+Math.floor(100*(j+1)/fragments.length)+'%';
    }
    if(playSession!==session)return;
    session.object=URL.createObjectURL(new Blob(parts,{type:'video/mp4'}));
    video.src=session.object;
    if(session.playNow)play();else video.load();
}
function mediaSource(session){
    const fragments=stream.segments;
    const source=new managed();
    session.object=URL.createObjectURL(source);
    const signal=session.stop.signal;
    let buffer=null,busy=false,loading=null;
    const buffered=t=>{
        const ranges=video.buffered;
        for(let j=0;j<ranges.length;j++)if(t>=ranges.start(j)&&t<ranges.end(j))return true;
        return false;
    };
    function changed(action){
        return new Promise((resolve,reject)=>{
            const done=()=>{detach();resolve()};
            const error=()=>{detach();reject(Error('Media buffer could not be updated'))};
            function detach(){
                buffer.removeEventListener('updateend',done);buffer.removeEventListener('error',error);
                signal.removeEventListener('abort',error);
            }
            buffer.addEventListener('updateend',done);
            buffer.addEventListener('error',error);
            signal.addEventListener('abort',error,{once:true});
            try{action()}catch(e){detach();reject(e)}
        });
    }
    // Keep the two surrounding groups of pictures for seamless backward
    // cuts and fetch toward the playhead, including its audio preroll.
    const windowAt=t=>{
        const index=Math.max(0,fragments.findLastIndex(q=>q.start<=t+.0001));
        return {index,i0:Math.max(0,index-1),last:fragments.findLastIndex(q=>q.start<t+16)};
    };
    async function pump(){
        if(!buffer||signal.aborted||source.readyState==='closed')return;
        if(busy){
            // Seeking far away while prefetching should take effect even
            // if the connection to the old fragment has stopped responding.
            if(loading){
                const {i0,last}=windowAt(ready?video.currentTime:session.time);
                if(loading.part<i0||loading.part>last)loading.stop.abort();
            }
            return;
        }
        busy=true;
        try{
            while(!signal.aborted){
                const {index,i0,last}=windowAt(ready?video.currentTime:session.time);
                let next=-1;
                for(let i=i0;i<=last;i++){
                    const f=fragments[i];
                    if(!buffered((f.start+f.stop)*.5)){next=i;break}
                }
                if(next===-1){
                    if(last===fragments.length-1&&source.readyState==='open'&&
                       buffered(Math.max(0,stream.duration-.12)))source.endOfStream();
                    break;
                }
                const keepAfter=fragments[Math.max(0,index-4)].start;
                const keepBefore=fragments[Math.min(last+4,fragments.length-1)].stop;
                const ranges=buffer.buffered;
                if(ranges.length&&ranges.start(0)<keepAfter-.2&&keepAfter>0)
                    await changed(()=>buffer.remove(0,keepAfter-.12));
                if(ranges.length&&ranges.end(ranges.length-1)>keepBefore+.3)
                    await changed(()=>buffer.remove(keepBefore+.12,stream.duration+.2));
                const stop=new AbortController(),cancel=()=>stop.abort();
                loading={part:next,stop};
                signal.addEventListener('abort',cancel,{once:true});
                let data;
                try{
                    data=await read(session,fragments[next],stop.signal);
                }catch(error){
                    if(stop.signal.aborted)continue;
                    throw error;
                }finally{
                    signal.removeEventListener('abort',cancel);
                    loading=null;
                }
                if(signal.aborted)return;
                await changed(()=>buffer.appendBuffer(data));
            }
        }catch(err){failed(session,err)}
        finally{busy=false}
    }
    source.addEventListener('sourceopen',async()=>{
        if(buffer||signal.aborted)return;
        try{
            busy=true;
            buffer=source.addSourceBuffer(stream.codec);
            source.duration=stream.duration;
            const init=await read(session,stream.init);
            if(signal.aborted)return;
            await changed(()=>buffer.appendBuffer(init));
            source.duration=stream.duration;
            busy=false;
            if(session.time)video.currentTime=session.time;
            session.pump=pump;
            await pump();
        }catch(e){failed(session,e)}
    },{signal});
    video.src=session.object;
    if(session.playNow)play();else video.load();
}
function start(t=0,mode=null,playNow=true,speed=1){
    if(playSession)clear();
    const native=!!video.canPlayType('application/vnd.apple.mpegurl');
    const mse=managed?.isTypeSupported?.(stream.codec);
    const session=playSession={stop:new AbortController(),time:t,playNow,exterior,
        mode:mode||(native?'native':mse?'stream':'file')};
    $('filmProblem').hidden=true;
    $('filmBuffer').textContent='Preparing film…';buffering(true);
    show(t);reveal();
    const options={signal:session.stop.signal};
    video.addEventListener('error',()=>failed(session,video.error),options);
    video.addEventListener('loadedmetadata',()=>{
        if(session.time)video.currentTime=session.time;
        if(speed!==1)video.playbackRate=speed;
        setCaption(caption);
        ready=true;
    },options);
    video.addEventListener('canplay',()=>buffering(false),options);
    video.addEventListener('play',reveal,options);
    video.addEventListener('playing',()=>{buffering(false);observeFrame(session)},options);
    video.addEventListener('waiting',()=>buffering(true),options);
    video.addEventListener('timeupdate',()=>{
        if(ready&&!document.hidden&&(!portrait.matches||!video.requestVideoFrameCallback))show(video.currentTime);
        session.pump?.();
    },options);
    video.addEventListener('seeking',()=>{
        if(ready){show(video.currentTime);buffering(true)}
        session.pump?.();
    },options);
    video.addEventListener('seeked',()=>{
        show(video.currentTime);buffering(false);
    },options);
    video.addEventListener('pause',()=>{reveal();if(ready)show(video.currentTime)},options);
    video.addEventListener('ended',()=>{show(stream.duration);reveal()},options);
    if(session.mode==='file')fileSource(session).catch(e=>failed(session,e));
    else if(session.mode==='native'){
        video.src=url(session.exterior?stream.soundtrack.hls.url:stream.playlist);
        if(playNow)play();else video.load();
    }
    else mediaSource(session);
    observeFrame(session);
}
function seek(i){
    const time=stream.chapters[i].time;
    if(!playSession)return;
    playSession.time=time;
    show(time);reveal();
    if(ready){video.currentTime=time;playSession.pump?.()}
    if(playSession.mode!=='file'||ready)play();
    else playSession.playNow=true;
}
function setCaption(value){
    caption=value;
    for(let j=0;j<video.textTracks.length;j++)video.textTracks[j].mode=j===caption?'showing':'disabled';
    $('filmText').value=String(value);
    $('textMenu').classList.toggle('on',value>=0);
}
function changeMix(){
    if(!playSession)return;
    const time=ready?video.currentTime:playSession.time;
    const playNow=ready?!video.paused:playSession.playNow;
    start(time,null,playNow,video.playbackRate);
}
if(stream.soundtrack){
    const menu=$('soundMenu'),mix=$('filmMix');
    const label=()=>{
        mix.value=exterior?'exterior':'radio';
        menu.title=exterior?'Exterior only':'NASA radio + exterior';
        menu.classList.toggle('on',exterior);
    };
    // Remember the choice when returning from 3D, for this tab only.
    try{exterior=sessionStorage.getItem('apollo.film.mix')==='exterior'}catch{}
    label();
    menu.hidden=false;
    mix.onchange=()=>{
        const requested=mix.value==='exterior';
        if(exterior===requested)return;
        exterior=requested;
        try{sessionStorage.setItem('apollo.film.mix',mix.value)}catch{}
        label();mix.blur();
        changeMix();
    };
}
function makeChapters(){
    for(const [id,chapter] of stream.chapters.entries()){
        const name=chapter.title;
        const stamp=Math.floor(chapter.time/60)+':'+pad(Math.floor(chapter.time)%60);
        const option=new Option(stamp+'  '+name,String(id));
        select.append(option);
        const button=document.createElement('button');
        button.className='part';button.type='button';
        const img=new Image();
        img.alt='';img.src=url(chapter.still);img.decoding='async';img.loading='lazy';
        const label=document.createElement('span'),b=document.createElement('b'),time=document.createElement('time');
        b.textContent=name;time.textContent=stamp;
        label.append(b,time);button.append(img,label);
        button.onclick=()=>seek(id);
        chapters.append(button);
    }
    for(const [file,label] of [['captions','English captions'],['guide','Mission time at each cut']]){
        const track=document.createElement('track');
        track.src=url(file+'.vtt');track.kind='subtitles';
        track.srclang='en';track.label=label;
        video.append(track);
    }
}
function openFilm(t=0,playNow=true){
    if(!chapters.children.length)makeChapters();
    if(!dialog.open)dialog.showModal();
    chapters.scrollTop=0;
    video.preload='auto';
    start(t,null,playNow);
}
function sourceShot(){
    const value=new URLSearchParams(location.search).get('shot');
    return value&&/^\d{1,4}$/.test(value)&&Number(value)<stream.frames?Number(value):null;
}
function closeFilm(){
    clear();dialog.close();
    const shot=sourceShot();
    if(shot!==null){
        // The phone's standalone window may have no Back button. Preserve
        // the selected view even when the viewer has moved through the film.
        const entry=new URL('shots.html#view-'+shot,location.href);
        const prev=document.referrer&&new URL(document.referrer);
        if(prev&&prev.origin===entry.origin&&prev.pathname===entry.pathname&&history.length>1)history.back();
        else location.replace(entry.href);
        return;
    }
    if(history.state?.film)history.back();
    else history.replaceState(null,'',location.pathname);
    button.focus({preventScroll:true});
}
button.onclick=()=>{
    history.pushState({film:true},'',location.pathname+'?film');
    openFilm();
};
select.onchange=()=>{seek(select.selectedIndex);select.blur()};
$('filmText').onchange=()=>{setCaption(Number($('filmText').value));$('filmText').blur()};
video.textTracks.addEventListener('change',()=>{
    if(!ready)return;
    caption=Array.from(video.textTracks).findIndex(t=>t.mode==='showing');
    $('filmText').value=String(caption);
    $('textMenu').classList.toggle('on',caption>=0);
});
for(const n of ['pointermove','pointerdown','keydown'])dialog.addEventListener(n,reveal);
$('closeFilm').onclick=closeFilm;
$('retryFilm').onclick=()=>start(video.currentTime||0);
dialog.addEventListener('cancel',e=>{e.preventDefault();closeFilm()});
for(const link of [$('phone3D'),$('jump3D')])link.addEventListener('click',()=>{
    if(ready&&(video.paused||video.seeking||!portrait.matches||!video.requestVideoFrameCallback))show(video.currentTime);
    const time=((index<0?0:index)+.5)/stream.fps;
    const shot=sourceShot();
    const address=location.pathname+'?film='+time.toFixed(6)+(shot===null?'':'&shot='+shot);
    history.replaceState(history.state?.film?{film:true}:null,'',address);
    video.pause();
});
function restore(){
    const query=new URLSearchParams(location.search);
    if(query.has('film')){
        const time=Number(query.get('film'));
        if(!dialog.open)openFilm(Number.isFinite(time)?Math.min(stream.duration,Math.max(0,time)):0,false);
    }else if(dialog.open){clear();dialog.close()}
}
window.addEventListener('popstate',restore);
window.addEventListener('pageshow',restore);
window.addEventListener('pagehide',()=>{if(dialog.open){clear();dialog.close()}});
restore();
})();

