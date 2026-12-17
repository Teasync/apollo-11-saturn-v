function touchGuide(){
    return '<h3>Camera</h3>'+
        '<p class="desc">Drag to aim or orbit. Pinch to zoom. Drag with two fingers to move along the vehicle. Double-tap a detail in orbit to move closer.</p>'+
        '<p class="desc">In Ground or Flyby, open the camera name to change position. Choose a vehicle to follow a stage as it falls away.</p>'+
        '<h3>Mission time</h3>'+
        '<p class="desc">Tap the clock to enter a time, or tap the list for mission events. Drag the timeline to seek. Slide up while dragging for finer control.</p>'+
        '<p class="desc">The filmstrip starts live highlights. Drag the camera at any point to take control.</p>'+
        '<h3>Picture</h3>'+
        '<p class="desc">Tap the eye for an unobstructed view, then tap the picture to bring the controls back. Adaptive targets 30 frames per second in motion and restores High detail when you pause. Low power caps playback at 20 frames per second. Choose Performance for a lighter load or Cinema for the most detail. Try a slow shutter for moving ice or Freeze for individual flakes.</p>';
}
// Above the rail, horizontal movement switches from the whole mission to
// 1 s per 20 px, then 1 s per 200 px. Never jump time when changing scales.
function precisionSeek(p,e,track){
    const fine=p.fine;
    if(!fine||e.pointerType!=='touch')return '';
    const up=fine.origin-e.clientY;
    const level=up>112?2:up>43?1:0;
    if(level>0)fine.unlocked=true;
    if(fine.unlocked){
        const dx=e.clientX-fine.x;
        track.t=level?clamp(fine.t+dx*(level===1?.05:.005),minTime,endTime)
                     :projectTime(clamp(projectTime(fine.t)+dx/track.width),1);
        track.x=projectTime(track.t);
        if(Math.abs(dx)>.2)p.moved=true;
    }
    fine.t=track.t;fine.x=e.clientX;
    return level===2?' · 5 ms/px':level===1?' · 50 ms/px':'';
}

// A seek can be waiting for a field required by the next image. Never
// label the previous framebuffer with the requested time. If the camera
// moves while the bytes arrive, follow the normal exposure cancellation.
function photoKey(p){
    const c=p.c;
    return JSON.stringify([p.time,p.mode,p.focus,p.presets[p.mode],p.quality,p.shake,p.watch,p.shutter,p.aperture,
        p.gpu.w,p.gpu.h,...c.slice(7,13),...c.slice(15,19),...c.slice(20,23)]);
}
function queuePhoto(p){
    if(p.playing)p.setPlayback(false);
    p.deferredPhoto=photoKey(p);
    p.toast('Saving when this view is ready…');
}
function finishPhoto(p){
    if(!p.deferredPhoto)return;
    const key=p.deferredPhoto;
    p.deferredPhoto=null;
    if(p.playing||p.scrubbing||key!==photoKey(p))return p.toast('View changed · image capture canceled');
    if(p.still){
        p.still.save=true;
        p.still.at=0;
    }else p.downloadStill();
}
