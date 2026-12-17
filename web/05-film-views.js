// The address carries a zero-based film frame, never a serialized camera.
// Load the corresponding solver time and viewpoint from the local edit.
const frameParameter=new URLSearchParams(location.search).get('frame');
const filmIndex=frameParameter && /^\d{1,4}$/.test(frameParameter) && Number(frameParameter)<filmClock.frames?
    Number(frameParameter):null;
// A standalone Home Screen window has no browser back button. A local
// viewer might have been opened in a separate tab or from a saved URL.
function addReturnLink(){
    if(filmIndex===null)return;
    const via=new URLSearchParams(location.search).get('via');
    let link=$('brand');
    const local=link.tagName!=='A';
    if(local&&via!=='shots')return;
    const seconds=(filmIndex+.5)/filmClock.fps;
    const source={
        film:['./?film='+seconds.toFixed(6),'Film','film',
            'M2 3h16v14H2zM6 3v14M14 3v14M2 8h4m-4 4h4m8-4h4m-4 4h4M6 10h8'],
        notes:['notes.html#view-'+filmIndex,'Notes','flight notes',
            'M10 5Q6 3 2 4v12q4-1 8 1 4-2 8-1V4q-4-1-8 1v12'],
        shots:[(local?'Stills/index.html':'shots.html')+'#view-'+filmIndex,'Shots','camera index',
            'M2 3h6v5H2zM12 3h6v5h-6zM2 12h6v5H2zM12 12h6v5h-6z']
    };
    if(!Object.hasOwn(source,via))return;
    if(local){
        const brand=link;
        link=document.createElement('a');
        link.id=brand.id;
        brand.replaceWith(link);
    }
    const [href,name,originName,icon]=source[via];
    link.href=href;
    link.title='Return to '+originName;
    link.setAttribute('aria-label',link.title);
    link.classList.add('return');
    link.innerHTML='<svg width="19" height="19" viewBox="0 0 20 20" fill="none" aria-hidden="true">'+
        '<path d="'+icon+'" stroke="currentColor" stroke-width="1.45" stroke-linejoin="round"/>'+
        '</svg><strong>'+name+'</strong>';
    const origin=document.referrer&&new URL(document.referrer);
    const back=new URL(link.href);
    link.onclick=ev=>{
        if(ev.ctrlKey||ev.shiftKey||ev.altKey||ev.metaKey||ev.button!==0)return;
        ev.preventDefault();
        if(origin&&origin.origin===back.origin&&origin.pathname===back.pathname&&history.length>1)history.back();
        else location.replace(link.href);
    };
}
function fromFilm(p){
    if(filmIndex===null)return;
    const s=filmClock.at(filmIndex),c=filmClock.view(filmIndex);
    p.c.set(c);
    p.time=c[0];p.mode=s.mode;p.focus=s.focus;
    p.watch=!!s.watch;p.presets[s.mode]=s.preset;
    p.shot=s;p.filmGain=c[18];
    if(p.mode===1&&p.presets[1]>2)p.rate=s.rate<.35?.1:.25;
    if(s.rate<.1)p.rate=.1;
}
function releaseFilmCamera(p){
    if(!p.shot)return;
    if(p.c[18]===p.filmGain)p.c[18]=1;
    p.shot=null;
}
