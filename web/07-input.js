Object.assign(FlightPlayer.prototype,{
    transition(){
        if(this.failed||this.gpu.g.isContextLost())return;
        if(window.matchMedia('(prefers-reduced-motion: reduce)').matches||document.hidden)return;
        const c=$('dissolve');
        // A short optical dissolve preserves framing when the observer
        // switches between widely separated stations.
        c.width=this.canvas.width;c.height=this.canvas.height;
        this.gpu.render();
        c.getContext('2d').drawImage(this.canvas,0,0);
        c.getAnimations().forEach(a=>a.cancel());
        c.animate([{opacity:1},{opacity:0}],{duration:252,easing:'ease-out'});
    },
    resetCamera(){
        releaseFilmCamera(this);
        this.skyShot=null;
        this.leaveReel();
        const c=this.c;
        c[7]=c[8]=c[10]=c[11]=c[21]=c[22]=0;
        c[9]=c[15]=1;
        this.needsRender=true;
    },
    camera(mode,fade=true){
        this.leaveReel();
        if(fade)this.transition();
        this.mode=mode;this.closeMenu();this.resetCamera();
        if(mode===1&&this.presets[1]>=3&&Math.abs(this.time-this.c[12])>6.){
            this.c[12]=clamp(this.time+3.,14,endTime);
            if(this.presets[1]>5)this.presets[1]=5;
        }
        this.controlsState();
        this.canvas.focus({preventScroll:true});
    },
    selectTarget(idx,fade=true){
        this.leaveReel();
        if(fade)this.transition();
        this.impactCamera=false;this.focus=idx;
        if(idx>0&&idx<=4&&this.time>=this.state[23+idx]+this.state[34]){
            this.seek(timesOfRelease[idx]-1.5);
            if(this.mode===0)this.mode=2;
            this.toast('Replaying '+targets[idx]+' separation');
        }
        this.resetCamera();this.controlsState();
    },
    chooseView(id){
        this.leaveReel();
        this.transition();this.presets[this.mode]=id;this.resetCamera();
        if(this.mode===1){
            if(id>=6){
                const stamp=id===customPass?this.gpu.e.timeAtAltitude(1000*this.passKm):views[1][id][2];
                this.focus=0;this.impactCamera=false;
                const slow=stamp>100?.1:stamp>50?.25:1;
                this.direction=1;this.setRate(slow);
                this.seek(stamp-Math.min(2.5,4*slow));this.c[12]=stamp;
                this.toast('Pass at '+formatTime(stamp,1));
            }else if(id===3||id===4||id===5){
                // With the vehicle still on the pad, station the camera for
                // the first overflight. In flight it is set just ahead.
                this.c[12]=Math.max(14,Math.min(endTime,this.time+3.5));
                if(id>3&&this.time>90)this.setRate(.1);
                this.toast('Pass at '+formatTime(this.c[12],1));
            }
        }
        this.controlsState();
    },
    zoomBy(factor){
        this.skyShot=null;
        this.leaveReel();
        const c=this.c;
        let low=.023,hi=23;
        if(this.mode===2){
            low=this.focus===0?.004:.015;
            hi=8e7/(Math.max(3,this.state[22])*2);
        }else if(this.mode===0){low=.001;hi=900.;}
        c[9]=clamp(c[9]*factor,low,hi);
        this.needsRender=true;
    },
    drag(dx,dy,pan){
        this.skyShot=null;
        this.leaveReel();
        const c=this.c;
        const size=Math.min(innerHeight,innerWidth);
        if(this.mode===0){
            const radians=2*this.state[9]/innerHeight;
            c[7]-=dx*radians;c[8]+=dy*radians;
        }else if(this.mode===2&&pan){
            // Project screen drag onto the longitudinal axis, so the user can
            // traverse the full vehicle even at high magnification.
            const f=this.gpu.frame;
            const axis=[f[112],f[113],f[114]];
            const vx=axis.reduce((s,k,i)=>s+k*f[i],0),vy=axis.reduce((s,k,i)=>s+k*f[4+i],0);
            const sy=this.state[7]*2*this.state[9]/Math.max(.5,this.state[22])/innerHeight;
            const longitudinal=(dy*vy-dx*vx)*sy/Math.max(.16,vx*vx+vy*vy);
            c[11]=clamp(c[11]+longitudinal,-.63,.63);
            c[10]=clamp(c[10]+(dx*vy+dy*vx)*sy,-.67,.67);
        }else if(this.mode===1&&pan){
            c[10]-=dx/size;c[11]+=dy/size;
        }else{
            let amount=3.8/size;
            if(this.mode===2&&c[9]<.1)amount*=.57;
            c[7]+=dx*amount;
            c[8]=clamp(c[8]+dy*amount,-3.,2.15);
        }
        this.needsRender=true;
    },
    setupCamera(){
        const el=this.canvas;
        el.addEventListener('contextmenu',e=>e.preventDefault());
        el.addEventListener('wheel',e=>{
            e.preventDefault();
            this.leaveReel();
            if(e.shiftKey&&this.mode===2){
                this.c[11]=clamp(this.c[11]-e.deltaY*.00075,-.65,.65);
                this.needsRender=true;
            }else this.zoomBy(Math.exp(clamp(e.deltaY*(e.ctrlKey?.012:.00143)*(e.deltaMode===1?16:1),-.63,.63)));
        },{passive:false});
        el.addEventListener('pointerdown',e=>{
            if(e.button>2)return;
            el.focus({preventScroll:true});el.setPointerCapture(e.pointerId);
            this.pointers.set(e.pointerId,{x:e.clientX,y:e.clientY});
            this.pan=e.button===1||e.button===2||e.shiftKey;
            this.traveled=0;el.classList.add('grabbing');
        });
        el.addEventListener('pointermove',e=>{
            const p=this.pointers.get(e.pointerId);
            if(!p)return;
            const dx=e.clientX-p.x,dy=e.clientY-p.y;
            this.traveled+=Math.hypot(dx,dy);
            if(this.pointers.size>=2){
                const second=[...this.pointers.values()].find(v=>v!==p);
                const a=Math.hypot(second.x-p.x,second.y-p.y);
                const b=Math.hypot(second.x-e.clientX,second.y-e.clientY);
                if(a>2&&b>2)this.zoomBy(a/b);
                this.drag(.5*dx,.5*dy,true);
                this.traveled=100;
            }else this.drag(dx,dy,this.pan||e.shiftKey);
            p.x=e.clientX;p.y=e.clientY;
        });
        const finish=e=>{
            this.pointers.delete(e.pointerId);
            if(!this.pointers.size){
                el.classList.remove('grabbing');
                if(this.gpu.motion&&!this.playing)this.needsRender=true;
            }
            if(this.traveled<4&&$('hud').hidden&&e.type==='pointerup')this.toggleCinema();
        };
        el.addEventListener('pointerup',finish);
        el.addEventListener('pointercancel',finish);
        el.addEventListener('dblclick',e=>{
            if(this.mode===2){
                this.drag(innerWidth/2-e.clientX,innerHeight/2-e.clientY,true);
                this.zoomBy(.53);
            }else this.resetCamera();
        });
    },
    setupControls(){
        const click=(id,f)=>$(id).addEventListener('click',f);
        click('play',()=>this.setPlayback(!this.playing));
        click('prev',()=>this.nextEvent(-1));
        click('next',()=>this.nextEvent(1));
        click('back',()=>this.seek(this.time-10));
        click('ahead',()=>this.seek(this.time+10));
        click('reverse',()=>this.setPlayback(true,-this.direction));
        click('sound',()=>this.toggleSound());
        click('stats',()=>this.toggleTelemetry());
        click('hide',()=>this.toggleCinema());
        click('full',()=>this.fullscreen());
        click('highlights',()=>this.toggleReel());
        click('home',()=>{this.transition();this.resetCamera();});
        click('horizon',()=>this.camera(2));
        click('closeMenu',()=>this.closeMenu());
        click('dismiss',()=>this.closeMenu());
        for(const el of document.querySelectorAll('[data-pop]')){
            el.setAttribute('aria-haspopup','dialog');
            el.addEventListener('click',()=>this.showMenu(el.dataset.pop,el));
        }
        for(const el of document.querySelectorAll('[data-mode]')){
            el.addEventListener('click',()=>this.camera(Number(el.dataset.mode)));
        }
        window.addEventListener('resize',()=>this.resize());
        document.addEventListener('fullscreenchange',()=>{this.controlsState();this.resize();});
        document.addEventListener('visibilitychange',()=>{
            if(document.hidden){this.pacing?.forget();this.gpu.padAhead?.stop()}
            this.pacing?.reset();this.t0=performance.now();this.syncSound(true);this.needsRender=true;
        });
        document.addEventListener('keydown',e=>{
            if(e.ctrlKey||e.metaKey||e.altKey)return;
            if(e.key==='Escape'){
                if(this.menu)this.closeMenu();
                else if($('hud').hidden)this.toggleCinema();
                return;
            }
            if(e.key==='Tab'&&this.menu){
                const items=Array.from($('menu').querySelectorAll('button,select,input'));
                const i=items.indexOf(document.activeElement);
                if((e.shiftKey&&i<=0)||(!e.shiftKey&&i===items.length-1)){
                    e.preventDefault();items[e.shiftKey?items.length-1:0].focus();
                }
                return;
            }
            if(e.target.closest('input,select,textarea'))return;
            const key=e.key.toLowerCase();
            if(e.repeat&&[' ','h','e','m','t','f','j','l','d','s'].includes(key)){e.preventDefault();return;}
            if(this.menu){
                if(key==='e'||key==='?')this.closeMenu();
                return;
            }
            switch(key){
                case ' ':case 'k':this.setPlayback(!this.playing);break;
                case 'j':this.setPlayback(true,-1);break;
                case 'l':this.setPlayback(true,1);break;
                case '[':this.nextEvent(-1);break;
                case ']':this.nextEvent(1);break;
                case 'arrowleft':case 'arrowright':
                    this.seek(this.time+(key==='arrowleft'?-1:1)*(e.shiftKey?60:5));break;
                case ',':case '.':this.setPlayback(false);this.seek(this.time+(key===','?-1:1)/30);break;
                case 'arrowup':case 'arrowdown':
                    this.leaveReel();
                    this.setRate(speeds[clamp(speeds.indexOf(this.rate)+(key==='arrowup'?1:-1),0,speeds.length-1)]);
                    this.toast(this.rate+'× playback');break;
                case 'home':this.seek(minTime,true);break;
                case 'end':this.seek(endTime,true);break;
                case 'd':this.toggleReel();break;
                case 's':this.saveFrame();break;
                case 't':this.toggleTelemetry();break;
                case 'h':this.toggleCinema();break;
                case 'm':this.toggleSound();break;
                case 'f':this.fullscreen();break;
                case 'r':this.resetCamera();break;
                case '1':case '2':case '3':this.camera(Number(key)-1);break;
                case '+':case '=':this.zoomBy(.83);break;
                case '-':this.zoomBy(1.2);break;
                case 'g':this.showMenu('goto',$('met'));break;
                case 'e':this.showMenu('chapters',$('events'));break;
                case '?':this.showMenu('help',$('shortcuts'));break;
                default:return;
            }
            e.preventDefault();
        });
    }
});
