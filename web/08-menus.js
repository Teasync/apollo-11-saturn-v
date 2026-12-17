const menuNames={
    chapters:'Mission events',targets:'Follow vehicle',views:'Camera position',speeds:'Playback speed',
    settings:'Settings',help:'Controls',goto:'Go to mission time'
};
const keys=[
    ['Camera',[
        ['Ground, flyby, orbit','1   2   3'],['Aim or orbit','Drag'],['Zoom','Scroll / pinch'],
        ['Move along vehicle','Shift + drag'],['Inspect detail','Double-click'],['Reset framing','R']]],
    ['Playback',[
        ['Play or pause','Space'],['Start or leave highlights','D'],['Reverse / forward','J / L'],['Slower / faster','↓ / ↑'],
        ['Seek 5 seconds','← / →'],['Seek 1 minute','Shift + ← / →'],
        ['Step 1/30 second',', / .'],['Fine scrub','Shift + drag rail'],
        ['Previous / next event','[ / ]'],['Mission events','E'],['Go to time','G']]],
    ['Display',[
        ['Toggle telemetry','T'],['Show or hide controls','H'],['Toggle fullscreen','F'],
        ['Save camera image','S'],['Mute sound','M'],['Show controls guide','?']]]
];
function lensOption(id,name,choices,selected){
    return '<label class="option"><span>'+name+'</span><select id="'+id+'">'+
        choices.map(([k,v])=>'<option value="'+k+'" '+(k===selected?'selected':'')+'>'+v+'</option>').join('')+
        '</select></label>';
}
function switchOption(id,name,checked){
    return '<label class="option"><span>'+name+'</span><input type="checkbox" id="'+id+'" '+(checked?'checked':'')+'></label>';
}
Object.assign(FlightPlayer.prototype,{
    closeMenu(){
        if(!this.menu)return;
        this.menu=null;
        $('menu').hidden=$('dismiss').hidden=true;
        $('menuContent').replaceChildren();
        const el=this.returnFocus;
        if(el){
            el.setAttribute('aria-expanded','false');
            if(el.offsetWidth&&el.offsetHeight)el.focus({preventScroll:true});
            else this.canvas.focus({preventScroll:true});
        }
        this.returnFocus=null;
    },
    showMenu(type,opener){
        this.closeMenu();
        if($('hud').hidden)this.toggleCinema();
        this.menu=type;
        this.returnFocus=opener;
        if(opener)opener.setAttribute('aria-expanded','true');
        const menu=$('menu'),body=$('menuContent');
        menu.className='glass '+type;
        menu.hidden=$('dismiss').hidden=false;
        setText('menuTitle',type==='views'?(this.mode===0?'Ground cameras':'Flyby cameras'):menuNames[type]);
        let html='';
        const selected=i=>i===this.currentEvent?' selected':'';
        if(type==='chapters'){
            html=points.map(({at,title,i,note})=>'<button class="item'+selected(i)+'" data-value="'+i+'" title="'+note+
                '"><time>'+formatTime(at,1)+'</time><span>'+title+'</span></button>').join('');
        }else if(type==='speeds'){
            html=speeds.map(k=>'<button class="'+(!this.directed&&k===this.rate?'selected':'')+'" data-value="'+k+'">'+k+'×</button>').join('');
        }else if(type==='views'){
            if(this.mode===0)html=switchOption('lock','Track vehicle',this.c[15]);
            html+=views[this.mode].map(([name,sub],i)=>{
                const title=this.mode===1&&i===6?
                    '<h3>Jump to flyby</h3><form class="goForm flyForm'+(this.presets[1]===customPass?' selected':'')+'">'+
                    '<label for="altitudeInput">Altitude</label><input id="altitudeInput" aria-label="Pass altitude in kilometers" type="number" '+
                    'min="0.05" max="191" step="0.001" required inputmode="decimal" value="'+this.passKm+'"><span>km</span>'+
                    '<button type="submit" title="Place a fixed camera along the ascent">Go</button></form>':'';
                return title+optionButton(name,sub,i,this.presets[this.mode]===i);
            }).join('');
        }else if(type==='targets'){
            if(this.mode===2)html=switchOption('departure','Look toward crew at separation',this.c[23]);
            html+=targets.map((name,i)=>{
                let sub=targetNames[i];
                if(i===0)sub='Auto switch';
                if(i>0&&i<5&&this.time>=this.state[23+i]+this.state[34])sub='Replay separation';
                else if(i>0&&i<5&&this.time>=this.state[23+i])sub='Ocean impact';
                else if(i>0&&i<5&&this.time>=timesOfRelease[i])sub='In free flight';
                return optionButton(name,sub,i,i===this.focus);
            }).join('');
            html+='<p class="desc">Pick a stage before separation to stay with it. Full mission follows the crew through extraction.</p>';
        }else if(type==='goto'){
            html='<form class="goForm"><input type="text" required aria-label="Mission time" autocomplete="off" id="goInput" value="'+
                formatTime(this.time,2,false).replace('−','-')+'"><button type="submit">Go</button></form>'+
                '<p class="desc">Enter hours, minutes and seconds or elapsed seconds. Use a minus sign for countdown.</p>';
        }else if(type==='settings'){
            const photos=this.gpu.hdr;
            html='<h3>Picture</h3>'+lensOption('quality','Render quality',
                [['auto','Adaptive'],['fast','Performance'],['high','High'],['cinema','Cinema']],this.quality)+
                (this.pacing?switchOption('lowPower','Low power · 20 fps',this.pacing.saver):'')+
                '<label class="option"><span>Exposure</span><input type="range" id="ev" min="-1.5" max="1.5" step=".05" value="'+Math.log2(this.c[18])+'"></label>'+
                switchOption('shake','Camera vibration',this.shake)+switchOption('readouts','Flight telemetry',this.telemetry)+
                (photos?'<section id="photoControls"><h3>Paused camera</h3>'+
                    lensOption('shutter','Shutter',shutterStops,this.shutter)+
                    lensOption('aperture','Aperture',pupilStops,this.aperture)+
                    '<div id="photoReading"></div><p class="desc" id="photoHint"></p></section>':'')+
                '<h3>Sound</h3><label class="option"><span>Volume</span><input type="range" id="volume" min="0" max="1" step=".01" value="'+this.audio.volume+'"></label>'+
                switchOption('nasa','NASA countdown at 1×',this.audio.comms)+
                '<h3>Player</h3>'+optionButton('Controls guide','?',0)+optionButton('Go to mission time','G',1)+optionButton('Save camera image','S',2);
        }else if(type==='help'){
            html=keys.map(([title,lines])=>'<h3>'+title+'</h3>'+lines.map(([name,key])=>
                '<div class="option"><span>'+name+'</span><kbd>'+key+'</kbd></div>').join('')).join('')+
                '<p class="desc">Use two fingers to pan or pinch on a touch screen. Tap the image to leave cinema view.</p>';
        }
        body.innerHTML=html;
        body.scrollTop=0;
        for(const el of body.querySelectorAll('button[data-value]')){
            el.addEventListener('click',()=>{
                const k=Number(el.dataset.value);
                this.closeMenu();
                if(type==='chapters')this.seek(points[k].at,true);
                if(type==='speeds')this.setRate(k);
                if(type==='targets')this.selectTarget(k);
                if(type==='views')this.chooseView(k);
                if(type==='settings')k===2?this.saveFrame():this.showMenu(k===0?'help':'goto',$('options'));
            });
        }
        if(type==='views'&&this.mode===0){
            $('lock').onchange=e=>{
                const c=this.c;
                c[16]=this.state[16];c[17]=this.state[17];
                c[15]=Number(e.target.checked);
                if(!c[15])c[20]=this.state[9]/c[9];
                c[7]=c[8]=0;
                this.needsRender=true;
            };
        }else if(type==='views'&&this.mode===1){
            const input=$('altitudeInput');
            input.form.onsubmit=e=>{
                e.preventDefault();
                this.passKm=input.valueAsNumber;
                this.closeMenu();this.chooseView(customPass);
            };
        }else if(type==='targets'&&this.mode===2){
            $('departure').onchange=e=>{
                this.watch=e.target.checked;this.c[23]=Number(this.watch);
                this.needsRender=true;
            };
        }else if(type==='settings'){
            const optics=()=>{
                if(!$('photoControls'))return;
                const cinema=this.quality==='cinema';
                const adaptive=!!this.pacing&&this.quality==='auto';
                const active=adaptive||cinema||this.quality==='high';
                $('shutter').disabled=$('aperture').disabled=!active;
                $('photoHint').textContent=!active?'Choose High or Cinema to use the paused camera.':
                    (adaptive?'Playback adjusts to your phone. Pause for High detail. ':'')+
                    (this.shutter===0?(cinema?'Auto adjusts the shutter to motion. ':'Auto freezes motion. '):
                     this.shutter===-1?'Freeze captures a single instant. ':'Longer exposures let moving details blur. ')+
                    'Lower ƒ-numbers soften the background.';
                this.exposureReading();
            };
            optics();
            if(this.pacing)$('lowPower').onchange=e=>{
                this.pacing.savePower(e.target.checked);
                if(this.playing)this.needsRender=true;
            };
            $('quality').onchange=e=>{this.quality=e.target.value;this.resolution=1;this.resize(true);optics()};
            for(const key of ['shutter','aperture'])if($(key)){
                $(key).onchange=e=>{this[key]=Number(e.target.value);this.needsRender=true;optics()};
            }
            $('ev').oninput=e=>{this.c[18]=Math.pow(2,Number(e.target.value));this.needsRender=true;};
            $('shake').onchange=e=>{this.shake=e.target.checked;this.needsRender=true;};
            $('readouts').onchange=()=>this.toggleTelemetry();
            $('volume').oninput=e=>{
                this.audio.volume=Number(e.target.value);
                this.audio.muted=!this.audio.volume;
                if(this.playing)this.enableSound();
                this.controlsState();this.syncSound();
            };
            $('nasa').onchange=e=>{this.audio.comms=e.target.checked;this.syncSound(true);};
        }else if(type==='goto'){
            const input=$('goInput');
            input.oninput=()=>input.setCustomValidity('');
            input.form.onsubmit=e=>{
                e.preventDefault();
                const t=toTime(input.value);
                if(!isFinite(t)||t<minTime||t>endTime){
                    input.setCustomValidity('Use a time from −00:01:00 to 04:19:03.');
                    input.reportValidity();return;
                }
                this.closeMenu();this.seek(t,true);
            };
            input.select();return;
        }
        const el=body.querySelector('.selected')||body.querySelector('button,input,select')||$('closeMenu');
        (el.matches('form')?el.querySelector('input'):el).focus({preventScroll:true});
        if(el.matches('.selected')){
            body.scrollTop+=el.getBoundingClientRect().top-body.getBoundingClientRect().top-(body.clientHeight-el.offsetHeight)*.46;
        }
    }
});
