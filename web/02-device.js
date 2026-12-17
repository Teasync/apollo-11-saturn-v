// Thin WebGL 2 device. Scene traversal, optics, light transport, transforms,
// tessellation, LOD selection and culling are owned by WebAssembly.
class Device{
    constructor(canvas,e){
        const g=canvas.getContext('webgl2',{alpha:false,antialias:false,depth:false,
            powerPreference:'high-performance',preserveDrawingBuffer:false});
        if(!g)throw Error('This simulation needs WebGL 2. Enable hardware acceleration and reopen in a current browser.');
        this.g=g; this.e=e; this.canvas=canvas;
        this.memory=e.memory.buffer;
        this.limit=g.getParameter(g.MAX_TEXTURE_SIZE);
        this.mobile=matchMedia('(pointer:coarse)').matches&&navigator.maxTouchPoints>0;
        this.maxFrame=Math.min(4096,this.limit,g.getParameter(g.MAX_RENDERBUFFER_SIZE),...g.getParameter(g.MAX_VIEWPORT_DIMS));
        this.ctrl=new Float64Array(this.memory,e.getInput(),24);
        this.state=new Float64Array(this.memory,e.getTelemetry(),40);
        this.frame=new Float32Array(this.memory,e.getFrame(),200);
        this.base=e.getDraws();
        this.draws=new Int32Array(this.memory,this.base,128*20);
        this.matrices=Array.from({length:128},(_,i)=>new Float32Array(this.memory,this.base+i*80,16));
        this.lightMatrices=[0,1].map(wide=>{
            const base=e.lightDraws(wide);
            return Array.from({length:128},(_,i)=>new Float32Array(this.memory,base+i*80,16));
        });
        this.hdr=!!g.getExtension('EXT_color_buffer_float');
        // A few offline tools ask specifically for full-float filtering.
        // The live image and lens use WebGL 2's filterable half floats.
        // Every 32-bit solver input or intermediate uses texelFetch.
        this.linear=!!g.getExtension('OES_texture_float_linear');
        this.aniso=g.getExtension('EXT_texture_filter_anisotropic');
        this.programs={}; this.tex={};
        this.sized=[];this.w=0;this.h=0;
        this.floatFormat=this.hdr?g.RGBA16F:g.RGBA8;
        this.units={foilMap:11,facets:8,carrierMap:15,stagingMap:15,moonMap:9,wakeCurve:12,ventA:10,ventB:11,startA:10,startB:11,noiseMap:0,earthMap:1,countyMap:2,districtMap:5,cloudMap:3,surfaceMap:4,turfMap:4,stencils:5,shadowMap:6,
          indirect:7,sonicMap:15,smokeNext:2,windA:1,windB:3,hotA:4,hotB:5,gasTube:14,eddyMap:7,shearMap:8,jetMap:6,mainTex:8,depthTex:9,fxTex:10,bloomTex:11,smokeField:12,
          nextTex:13,lightTex:14,weatherField:15,dynamics:7,shadeSteamA:12,shadeSteamB:14,lagoonMap:13,regionMap:8,stormMap:10,nightMap:11,scrubMap:14,shadeMap:9,wideShadow:13,
          cloudLight:3,cloudPass:10};
    }
    makeProgram(name,frag,vert='full.vert',defs=''){
        const g=this.g;
        const program=g.createProgram();
        for(const [type,file] of [[g.VERTEX_SHADER,vert],[g.FRAGMENT_SHADER,frag]]){
            const str='#version 300 es\n'+defs+'\n'+source['common.glsl']+'\n'+source[file+'.glsl'];
            const shader=g.createShader(type);
            g.shaderSource(shader,str);g.compileShader(shader);
            if(!g.getShaderParameter(shader,g.COMPILE_STATUS)){
                console.error(str.split('\n').map((s,i)=>(i+1)+' '+s).join('\n'));
                throw Error(file+'\n'+g.getShaderInfoLog(shader));
            }
            g.attachShader(program,shader);g.deleteShader(shader);
        }
        g.linkProgram(program);
        if(!g.getProgramParameter(program,g.LINK_STATUS))throw Error('Link failed — '+name+'\n'+g.getProgramInfoLog(program));
        g.useProgram(program);
        const u={};
        for(let i=0;i<g.getProgramParameter(program,g.ACTIVE_UNIFORMS);++i){
            const info=g.getActiveUniform(program,i);
            const loc=g.getUniformLocation(program,info.name);
            u[info.name]=loc;
            if(loc!=null&&info.name in this.units)g.uniform1i(loc,this.units[info.name]);
        }
        const index=g.getUniformBlockIndex(program,'CameraBlock');
        if(index!==g.INVALID_INDEX)g.uniformBlockBinding(program,index,0);
        this.programs[name]={program,u};
    }
    use(name){
        const p=this.programs[name];
        this.g.useProgram(p.program);
        return p.u;
    }
    bind(name,tex,target=this.g.TEXTURE_2D){
        const g=this.g;g.activeTexture(g.TEXTURE0+this.units[name]);g.bindTexture(target,tex);
    }
    filtering(target,filter,wrap){
        const g=this.g;
        g.texParameteri(target,g.TEXTURE_WRAP_S,wrap);g.texParameteri(target,g.TEXTURE_WRAP_T,wrap);
        if(target===g.TEXTURE_3D)g.texParameteri(target,g.TEXTURE_WRAP_R,wrap);
        g.texParameteri(target,g.TEXTURE_MIN_FILTER,filter);
        g.texParameteri(target,g.TEXTURE_MAG_FILTER,filter===g.NEAREST?g.NEAREST:g.LINEAR);
    }
    image(name,bitmap,repeat=true){
        const g=this.g,tex=g.createTexture(),t=g.TEXTURE_2D;
        this.tex[name]=tex;this.bind(name,tex);
        g.pixelStorei(g.UNPACK_COLORSPACE_CONVERSION_WEBGL,g.NONE);
        if(name==='stencils'||name==='scrubMap')g.pixelStorei(g.UNPACK_PREMULTIPLY_ALPHA_WEBGL,true);
        const mono=name==='nightMap';
        g.texImage2D(t,0,mono?g.R8:g.RGBA8,mono?g.RED:g.RGBA,g.UNSIGNED_BYTE,bitmap);
        if(name==='stencils'||name==='scrubMap')g.pixelStorei(g.UNPACK_PREMULTIPLY_ALPHA_WEBGL,false);
        this.filtering(t,g.LINEAR_MIPMAP_LINEAR,name==='turfMap'?g.MIRRORED_REPEAT:repeat?g.REPEAT:g.CLAMP_TO_EDGE);
        g.generateMipmap(t);
        if(this.aniso)g.texParameterf(t,this.aniso.TEXTURE_MAX_ANISOTROPY_EXT,4);
    }
    volume(name,w,h,d,data,repeat,half=false){
        const g=this.g,tex=g.createTexture(),t=g.TEXTURE_3D;
        this.tex[name]=tex;
        this.bind(name,tex,t);
        g.texImage3D(t,0,half?g.RGBA16F:g.RGBA8,w,h,d,0,g.RGBA,half?g.FLOAT:g.UNSIGNED_BYTE,data);
        this.filtering(t,g.LINEAR,repeat?g.REPEAT:g.CLAMP_TO_EDGE);
    }
    makeTarget(w,h,color=true,depth=false,shadow=false,format=this.floatFormat){
        const g=this.g,t=g.TEXTURE_2D;
        const obj={w,h,fb:g.createFramebuffer()};
        g.bindFramebuffer(g.FRAMEBUFFER,obj.fb);
        g.activeTexture(g.TEXTURE15);
        if(color){
            obj.tex=g.createTexture();
            g.bindTexture(t,obj.tex);
            g.texStorage2D(t,1,format,w,h);
            this.filtering(t,format===g.RGBA32F?g.NEAREST:g.LINEAR,g.CLAMP_TO_EDGE);
            g.framebufferTexture2D(g.FRAMEBUFFER,g.COLOR_ATTACHMENT0,t,obj.tex,0);
        }else{g.drawBuffers([g.NONE]);g.readBuffer(g.NONE);}
        if(depth){
            obj.depth=g.createTexture();
            g.bindTexture(t,obj.depth);
            g.texStorage2D(t,1,g.DEPTH_COMPONENT24,w,h);
            this.filtering(t,shadow?g.LINEAR:g.NEAREST,g.CLAMP_TO_EDGE);
            if(shadow){
                g.texParameteri(t,g.TEXTURE_COMPARE_MODE,g.COMPARE_REF_TO_TEXTURE);
                g.texParameteri(t,g.TEXTURE_COMPARE_FUNC,g.LEQUAL);
            }
            g.framebufferTexture2D(g.FRAMEBUFFER,g.DEPTH_ATTACHMENT,t,obj.depth,0);
        }
        if(g.checkFramebufferStatus(g.FRAMEBUFFER)!==g.FRAMEBUFFER_COMPLETE)
            throw Error('Offscreen buffer is incomplete');
        if(!shadow)this.sized.push(obj);
        return obj;
    }
    volumeTarget(w,h){
        const g=this.g,fb=this.makeTarget(w,h);
        fb.optical=g.createTexture();
        g.bindTexture(g.TEXTURE_2D,fb.optical);
        g.texStorage2D(g.TEXTURE_2D,1,this.hdr?g.RG16F:g.RG8,w,h);
        this.filtering(g.TEXTURE_2D,g.NEAREST,g.CLAMP_TO_EDGE);
        g.framebufferTexture2D(g.FRAMEBUFFER,g.COLOR_ATTACHMENT1,g.TEXTURE_2D,fb.optical,0);
        g.drawBuffers([g.COLOR_ATTACHMENT0,g.COLOR_ATTACHMENT1]);
        if(g.checkFramebufferStatus(g.FRAMEBUFFER)!==g.FRAMEBUFFER_COMPLETE)
            throw Error('Volume buffer is incomplete');
        return fb;
    }
    msTarget(w,h){
        const g=this.g;
        const available=g.getInternalformatParameter(g.RENDERBUFFER,this.floatFormat,g.SAMPLES);
        const n=Array.from(available).find(k=>k<=4&&k>1);
        if(!n)return null;
        const obj={w,h,fb:g.createFramebuffer(),buffers:[]};
        g.bindFramebuffer(g.FRAMEBUFFER,obj.fb);
        for(const [format,a] of [[this.floatFormat,g.COLOR_ATTACHMENT0],[g.DEPTH_COMPONENT24,g.DEPTH_ATTACHMENT]]){
            const buf=g.createRenderbuffer();
            obj.buffers.push(buf);
            g.bindRenderbuffer(g.RENDERBUFFER,buf);
            g.renderbufferStorageMultisample(g.RENDERBUFFER,n,format,w,h);
            g.framebufferRenderbuffer(g.FRAMEBUFFER,a,g.RENDERBUFFER,buf);
        }
        this.sized.push(obj);
        return g.checkFramebufferStatus(g.FRAMEBUFFER)===g.FRAMEBUFFER_COMPLETE?obj:null;
    }
    target(target){
        const g=this.g;
        g.bindFramebuffer(g.FRAMEBUFFER,target?target.fb:null);
        g.viewport(0,0,target?target.w:this.canvas.width,target?target.h:this.canvas.height);
    }
    upload(t,geom){
        const g=this.g;
        const id=g.createBuffer();g.bindBuffer(t,id);
        g.bufferData(t,geom,g.STATIC_DRAW);
    }
    async init(){
        const g=this.g,e=this.e;
        e.resetCaches();
        const images=Promise.all(Object.entries(assets).map(async ([k,v])=>{
            const img=new Image();
            img.src=v;
            await img.decode();
            const name=k==='surfaces'?'surfaceMap':k+'Map';
            const factor=this.limit/Math.max(img.width,img.height);
            if(factor<1){
                const scaled=await createImageBitmap(img,{resizeWidth:Math.round(img.width*factor),
                    resizeHeight:Math.round(img.height*factor),resizeQuality:'high',colorSpaceConversion:'none'});
                this.image(name,scaled);scaled.close();
            }else this.image(name,img);
        }));
        this.makeProgram('depth','depth.frag','object.vert','#define DEPTH\n');
        this.makeProgram('objects','object.frag','object.vert');
        this.makeProgram('cutout','object.frag','object.vert','#define CUTOUT\n');
        this.makeProgram('sky','sky.frag');
        if(this.hdr){
            this.makeProgram('clouds','sky.frag','full.vert','#define CLOUD_PASS\n');
            this.makeProgram('aerial','sky.frag','full.vert','#define AERIAL\n');
        }
        this.makeProgram('stars','stars.frag','stars.vert');
        this.makeProgram('moon','moon.frag','moon.vert');
        this.makeProgram('post','post.frag');
        this.makeProgram('bloom','bloom.frag');
        this.makeProgram('meter','meter.frag');
        this.makeProgram('particles','splat.frag','splat.vert');
        this.makeProgram('wake','splat.frag','splat.vert','#define DISTANT_WAKE\n');
        this.makeProgram('resolveWake','wake-resolve.frag');
        this.makeProgram('ice','ice.frag','ice.vert');
        this.makeProgram('medium','medium.frag');
        this.makeProgram('compose','compose.frag');
        this.ubo=g.createBuffer();g.bindBuffer(g.UNIFORM_BUFFER,this.ubo);
        g.bufferData(g.UNIFORM_BUFFER,this.frame.byteLength,g.DYNAMIC_DRAW);g.bindBufferBase(g.UNIFORM_BUFFER,0,this.ubo);
        this.stars=g.createVertexArray();
        g.bindVertexArray(this.stars);
        this.numStars=e.starCount();
        this.upload(g.ARRAY_BUFFER,new Uint8Array(this.memory,e.getStars(),8*this.numStars));
        g.enableVertexAttribArray(0);g.vertexAttribPointer(0,3,g.SHORT,true,8,0);
        g.enableVertexAttribArray(1);g.vertexAttribPointer(1,2,g.UNSIGNED_BYTE,false,8,6);
        this.empty=g.createVertexArray();
        if(this.mobile)this.meshes=new MobileMeshes(this);
        else{
            this.vao=g.createVertexArray();
            g.bindVertexArray(this.vao);
            this.upload(g.ARRAY_BUFFER,new Uint8Array(this.memory,e.getVertices(),e.vertexBytes()));
            this.upload(g.ELEMENT_ARRAY_BUFFER,new Uint32Array(this.memory,e.getIndices(),e.indexCount()));
            bindGeometry(g);
        }
        g.bindVertexArray(null);
        this.volume('noiseMap',128,128,128,new Uint8Array(this.memory,e.getNoise(),128**3*4),true);
        this.tex.foilMap=g.createTexture();
        this.bind('foilMap',this.tex.foilMap);
        g.texImage2D(g.TEXTURE_2D,0,g.RGBA8,512,512,0,g.RGBA,g.UNSIGNED_BYTE,decodeBinary(insulation));
        this.filtering(g.TEXTURE_2D,g.LINEAR_MIPMAP_LINEAR,g.REPEAT);
        g.generateMipmap(g.TEXTURE_2D);
        if(this.aniso)g.texParameterf(g.TEXTURE_2D,this.aniso.TEXTURE_MAX_ANISOTROPY_EXT,4);
        this.volume('eddyMap',80,80,80,decodeBinary(eddies),true);
        this.volume('indirect',14,24,56,null,false,true);
        // The light probes already live in RGBA16F. Converting the 56
        // planes in the driver on every upload is slow on iOS WebKit.
        // Convert once in a reusable typed array, then send the same
        // half-float bits with the view type WebGL 2 expects.
        if(this.mobile&&typeof Float16Array!=='undefined'){
            this.probes=new Float16Array(14*24*56*4);
            this.probeBits=new Uint16Array(this.probes.buffer);
        }
        this.sections=new Float32Array(this.memory,e.gasSections(),384*5*4);
        this.volume('carrierMap',112,112,96,null,false);
        this.lastFanTime=null;
        this.tex.gasTube=g.createTexture();
        this.bind('gasTube',this.tex.gasTube);
        g.texStorage2D(g.TEXTURE_2D,1,g.RGBA16F,384,5);
        this.filtering(g.TEXTURE_2D,g.LINEAR,g.CLAMP_TO_EDGE);
        const clouds=this.tex.weatherField=g.createTexture();
        this.bind('weatherField',clouds,g.TEXTURE_3D);
        const cn=g.getParameter(g.MAX_3D_TEXTURE_SIZE)<384?192:384,cy=48;
        this.weatherWidth=cn;
        const volume=e.weatherVolume(),distance=e.clearWeather();
        if(cn===192)e.compactWeather();
        g.texImage3D(g.TEXTURE_3D,0,g.RG8,cn,cn,cy,0,g.RG,g.UNSIGNED_BYTE,
            new Uint8Array(this.memory,volume,cn*cn*cy*2));
        this.filtering(g.TEXTURE_3D,g.LINEAR,g.REPEAT);
        g.texParameteri(g.TEXTURE_3D,g.TEXTURE_WRAP_R,g.CLAMP_TO_EDGE);
        // Share a texture array across four sea and three lagoon spectra,
        // twelve clear-air bricks and seven air transport tables. This
        // stays within WebGL 2's minimum of 16 fragment texture units.
        const surface=this.tex.dynamics=g.createTexture();
        this.bind('dynamics',surface,g.TEXTURE_2D_ARRAY);
        g.texStorage3D(g.TEXTURE_2D_ARRAY,8,g.RGBA8,128,128,26);
        g.texSubImage3D(g.TEXTURE_2D_ARRAY,0,0,0,16,128,128,7,g.RGBA,g.UNSIGNED_BYTE,decodeBinary(atmosphereLut));
        this.filtering(g.TEXTURE_2D_ARRAY,g.LINEAR_MIPMAP_LINEAR,g.REPEAT);
        const mask=new Uint8Array(this.memory,distance,96*96*12);
        const field=new Uint8Array(mask.length*4);
        for(let i=0;i<mask.length;i++)field[i*4]=mask[i];
        g.texSubImage3D(g.TEXTURE_2D_ARRAY,0,0,0,4,96,96,12,g.RGBA,g.UNSIGNED_BYTE,field);
        this.waveTime=null;
        this.pondTime=null;
        const maps=await weatherMaps;
        for(const [i,name] of ['cloudMap','stormMap'].entries()){
            const {w,h,d,out}=maps[i];
            const t=g.TEXTURE_2D_ARRAY,tex=this.tex[name]=g.createTexture();
            this.bind(name,tex,t);
            g.texStorage3D(t,1+Math.floor(Math.log2(w)),g.RGBA8,w,h,d);
            g.texSubImage3D(t,0,0,0,0,w,h,d,g.RGBA,g.UNSIGNED_BYTE,out);
            this.filtering(t,g.LINEAR_MIPMAP_LINEAR,g.REPEAT);
            g.texParameteri(t,g.TEXTURE_WRAP_T,g.CLAMP_TO_EDGE);
            g.generateMipmap(t);
        }
        this.image('stencils',createStencils(this.limit),false);
        const shade=this.tex.shadeMap=g.createTexture();
        this.bind('shadeMap',shade);
        const canopy=new Uint8Array(this.memory,e.groundShade(),2048*2048);
        const zones=new Uint8Array(await shorelines);
        const shadeData=new Uint8Array(2048*2048*4);
        for(let i=0;i<2048*2048;i++){
            shadeData[4*i]=canopy[i];
            shadeData[4*i+1]=zones[3*i];
            shadeData[4*i+2]=zones[3*i+1];
            shadeData[4*i+3]=zones[3*i+2];
        }
        this.bind('shadeMap',shade);
        g.texImage2D(g.TEXTURE_2D,0,g.RGBA8,2048,2048,0,g.RGBA,g.UNSIGNED_BYTE,shadeData);
        this.filtering(g.TEXTURE_2D,g.LINEAR_MIPMAP_LINEAR,g.CLAMP_TO_EDGE);
        g.generateMipmap(g.TEXTURE_2D);
        this.tex.smokeField=g.createTexture();
        this.bind('smokeField',this.tex.smokeField,g.TEXTURE_3D);
        g.texStorage3D(g.TEXTURE_3D,1,g.RGBA8,88,56,120);
        this.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
        this.tex.wakeCurve=g.createTexture();
        this.bind('wakeCurve',this.tex.wakeCurve);
        g.texStorage2D(g.TEXTURE_2D,1,g.RGBA32F,512,3);
        this.filtering(g.TEXTURE_2D,g.NEAREST,g.CLAMP_TO_EDGE);
        this.wakeCurve=new Float32Array(this.memory,e.getWake(),512*3*4);
        this.particleVAO=g.createVertexArray();
        g.bindVertexArray(this.particleVAO);
        this.puffBuffer=g.createBuffer();
        g.bindBuffer(g.ARRAY_BUFFER,this.puffBuffer);
        g.bufferData(g.ARRAY_BUFFER,Math.max(e.iceCapacity(),1700+e.waterCapacity())*48,g.STREAM_DRAW);
        for(let i=0;i<3;i++){
            g.enableVertexAttribArray(i);g.vertexAttribPointer(i,4,g.FLOAT,false,48,i*16);
            g.vertexAttribDivisor(i,1);
        }
        g.bindVertexArray(null);

        await images;
        this.fluid=new FlowCache(this,await padSequence);
        this.vents=new VentCache(this,await ventSequence);
        this.startup=new StartCache(this,await startSequence);
        // Two plume scales share a sampler. The annular region has its
        // own periodic guard samples for its axial and azimuthal seams.
        this.volume('jetMap',192,96,128,null,false);
        g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,192,96,16,g.RGBA,g.UNSIGNED_BYTE,new Uint8Array(await exhaustFlow));
        g.texSubImage3D(g.TEXTURE_3D,0,0,0,16,192,96,112,g.RGBA,g.UNSIGNED_BYTE,await annulus);
        const shear=this.tex.shearMap=g.createTexture();
        this.bind('shearMap',shear,g.TEXTURE_3D);
        g.texImage3D(g.TEXTURE_3D,0,g.RG8,240,240,180,0,g.RG,g.UNSIGNED_BYTE,new Uint8Array(await turbulentShear));
        this.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
        g.texParameteri(g.TEXTURE_3D,g.TEXTURE_WRAP_R,g.REPEAT);
        const sonic=this.tex.sonicMap=g.createTexture();
        this.bind('sonicMap',sonic,g.TEXTURE_3D);
        // WebGL 2 devices can be limited to 256 texels on a 3-D axis.
        // Fold the 120-row streamline charts into the back 57 slices,
        // overlapping at frame 56 so interpolation never crosses a seam.
        const parcel=new Uint8Array(await sonicField),row=96*4;
        g.texStorage3D(g.TEXTURE_3D,1,g.RGBA8,96,240,170);
        g.pixelStorei(g.UNPACK_IMAGE_HEIGHT,360);
        g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,96,240,113,g.RGBA,g.UNSIGNED_BYTE,parcel);
        for(let i=0;i<2;i++)
            g.texSubImage3D(g.TEXTURE_3D,0,0,120*i,113,96,120,57,g.RGBA,g.UNSIGNED_BYTE,parcel,(240+56*i*360)*row);
        g.pixelStorei(g.UNPACK_IMAGE_HEIGHT,0);
        this.filtering(g.TEXTURE_3D,g.LINEAR,g.CLAMP_TO_EDGE);
        this.target(null);
    }
    weatherTarget(light,pass){
        const g=this.g;
        const layer={fb:g.createFramebuffer(),w:light.w,h:light.h,light,pass};
        this.sized.push(layer);
        g.bindFramebuffer(g.FRAMEBUFFER,layer.fb);
        g.framebufferTexture2D(g.FRAMEBUFFER,g.COLOR_ATTACHMENT0,g.TEXTURE_2D,light.tex,0);
        g.framebufferTexture2D(g.FRAMEBUFFER,g.COLOR_ATTACHMENT1,g.TEXTURE_2D,pass.tex,0);
        g.drawBuffers([g.COLOR_ATTACHMENT0,g.COLOR_ATTACHMENT1]);
        return g.checkFramebufferStatus(g.FRAMEBUFFER)===g.FRAMEBUFFER_COMPLETE?layer:null;
    }
    size(w,h){
        if(w===this.w&&h===this.h)return;
        this.w=w;this.h=h;
        this.canvas.width=w;this.canvas.height=h;
        const g=this.g;
        for(const x of this.sized){
            g.deleteFramebuffer(x.fb);
            if(x.tex)g.deleteTexture(x.tex);
            if(x.optical)g.deleteTexture(x.optical);
            if(x.depth)g.deleteTexture(x.depth);
            if(x.buffers)x.buffers.forEach(b=>g.deleteRenderbuffer(b));
        }
        this.sized=[];this.negative=null;this.focusMap=null;
        const resolution=Math.min(this.limit,this.motion?.shadow??(this.mobile?2048:this.ctrl[13]>2?4096:this.ctrl[13]>1?3072:2048));
        if(this.shadow?.w!==resolution){
            for(const old of [this.shadow,this.padShadow])if(old){
                g.deleteFramebuffer(old.fb);g.deleteTexture(old.depth);
            }
            this.shadow=this.makeTarget(resolution,resolution,false,true,true);
            this.bind('shadowMap',this.shadow.depth);
            this.padShadow=this.makeTarget(resolution,resolution,false,true,true);
        }
        this.main=this.makeTarget(w,h,true,true);
        this.transparent=this.makeTarget(w,h);
        this.effects=this.makeTarget(w,h);
        // At runtime a paced phone always uses the small volume. Avoid
        // allocating its unused full-size companion or multisample resolve.
        const scale=this.motion?.volume??(this.ctrl[13]===0?.455:this.ctrl[13]===1?.514:.573);
        this.fullVolume=this.motion?null:this.volumeTarget(w,h);
        this.scaledVolume=this.motion||this.adaptive||this.ctrl[13]===0?
            this.volumeTarget(Math.max(1,Math.round(w*scale)),Math.max(1,Math.round(h*scale))):null;
        this.pyramid=[];this.up=[];
        this.meter=this.makeTarget(1,1);
        for(let i=0;i<6;i++){
            const x=Math.max(1,w>>(i+1)),y=Math.max(1,h>>(i+1));
            this.pyramid.push(this.makeTarget(x,y));
            if(i<5)this.up.push(this.makeTarget(x,y));
        }
        // Both pairs are idle until after the sky pass. Their textures
        // belong to the original targets and are released only once.
        if(this.hdr){
            this.cloudLayer=this.weatherTarget(this.pyramid[0],this.up[0]);
            this.limbLayer=this.weatherTarget(this.transparent,this.effects);
        }
        this.msaa=!this.motion&&this.ctrl[13]>=1?this.msTarget(w,h):null;
    }
    prepareMirrors(){
        const g=this.g,e=this.e;
        if(!this.programs.mirrors){
            this.makeProgram('zOnly','depth.frag','object.vert');
            this.makeProgram('mirrors','object.frag','object.vert','#define TRACE\n');
            const h=e.mirrorRows(),width=1024;
            const data=new Float32Array(this.memory,e.mirrorNodes(),width*h*4);
            const tex=this.tex.facets=g.createTexture();
            this.bind('facets',tex);
            g.texImage2D(g.TEXTURE_2D,0,g.RGBA32F,width,h,0,g.RGBA,g.FLOAT,data);
            this.filtering(g.TEXTURE_2D,g.NEAREST,g.CLAMP_TO_EDGE);
        }
        this.bind('facets',this.tex.facets);
        const u=this.use('mirrors');
        g.uniformMatrix4fv(u['instances[0]'],false,new Float32Array(this.memory,e.mirrorTransforms(),13*16));
    }
    drawShadow(wide,moving){
        const target=wide?this.padShadow:this.shadow;
        if(moving&&!this.e.updateLight(Number(wide))&&target.valid)return;
        this.target(target);
        this.g.clear(this.g.DEPTH_BUFFER_BIT);
        this.drawBatches('depth',wide?4:2,0,moving?this.lightMatrices[Number(wide)]:null);
        target.valid=moving;
    }
    drawScene(){
        const trace=this.ctrl[0]>=161.5&&this.frame[15]>52000&&this.frame[59]<2500
            &&(this.ctrl[13]>=3||(!this.mobile&&this.ctrl[13]>=2));
        if(trace){
            this.prepareMirrors();
            // Prime sample coverage before tracing the metal underneath
            // the insulation, the hidden side of a bell or the interior
            // of the LM. Both vertex programs use the same projection.
            const g=this.g;
            g.colorMask(false,false,false,false);
            this.drawBatches('zOnly',1);
            g.colorMask(true,true,true,true);
            g.depthFunc(g.EQUAL);g.depthMask(false);
            this.drawBatches('mirrors',1);
            g.depthMask(true);g.depthFunc(g.GREATER);
        }else this.drawBatches('objects',1);
        this.drawBatches('cutout',1,8);
    }
    drawBatches(program,mask,cutout=0,light=null){
        const g=this.g;
        if(!this.meshes)g.bindVertexArray(this.vao);
        const u=this.use(program);
        const shadow=mask!==1;
        if(shadow){
            g.uniform1i(u.wide,Number(mask===4));
            g.uniform1i(u.lightSpace,light?1:0);
        }
        const cmds=this.draws;
        let caster=0;
        for(let i=0;i<this.count;i++){
            const k=i*20;
            if(!(cmds[k+18]&mask)||(!shadow&&(cmds[k+18]&8)!==cutout))continue;
            g.uniformMatrix4fv(u.model,false,light?light[caster++]:this.matrices[i]);
            if(!shadow&&u.objectId)g.uniform1i(u.objectId,cmds[k+19]);
            if(this.meshes)this.meshes.draw(i);
            else g.drawElements(g.TRIANGLES,cmds[k+17],g.UNSIGNED_INT,cmds[k+16]*4);
        }
    }
    quad(name,fb){
        this.target(fb);this.use(name);
        const g=this.g;g.bindVertexArray(this.empty);g.drawArrays(g.TRIANGLES,0,3);
    }
    focusLens(count){
        const g=this.g,w=13,ref=this.frame[59];
        if(!this.programs.focus)this.makeProgram('focus','focus.frag');
        if(!this.focusMap)this.focusMap=this.makeTarget(w,w);
        this.bind('depthTex',this.main.depth);
        this.quad('focus',this.focusMap);
        const values=new Float32Array(w*w*4);
        g.readPixels(0,0,w,w,g.RGBA,g.FLOAT,values);
        // Reject stars, distant terrain and occasional ice passing the
        // lens. The median is insensitive to small holes and ray misses.
        const depths=[];
        for(let i=0;i<values.length;i+=4){
            const ratio=values[i];
            if(ratio>.591&&ratio<3.81)depths.push(ref/ratio);
        }
        depths.sort((a,b)=>a-b);
        const distance=Math.max(1,depths.length>=4?depths[depths.length>>1]:ref);
        // A very close subject can subtend most of the frame. Stop down
        // until the pupil samples cover the near edge of the focus group.
        const near=depths[Math.floor(depths.length*.12)]||distance;
        const cone=this.h*.025/(8*this.frame[3]**2)*Math.max(0,1/near-1/distance);
        const iris=Math.max(count>4?4.5:6.3,cone/(.72*Math.sqrt(count)));
        return {focus:distance-ref,iris,height:.025,range:distance};
    }
    waterVisible(){
        const f=this.frame;
        if(f[15]>=197000)return false;
        // Direct views of the surface. No ray can intercept it closer
        // than the local altitude. At this footprint the sky shader
        // analytically integrates all four normal distributions.
        if(f[15]>14000&&f[96]>0&&f[15]/f[96]*(f[199]>.5?.404:.926)>155)return false;
        // Lower bound on zenith dot view over the entire film gate.
        // An upward-looking camera cannot hit the opaque sea surface.
        // Include the subpixel jitter of an accumulated exposure.
        const vertical=i=>f[12]*f[i]+f[13]*f[i+1]+f[14]*f[i+2];
        const cone=f[3]*(f[7]*Math.abs(vertical(0))*(1+Math.abs(f[196]))
                          +Math.abs(vertical(4))*(1+Math.abs(f[197])));
        return vertical(8)-cone<.000005;
    }
    waterWaves(){
        const g=this.g,t=this.ctrl[0],visible=this.waterVisible();
        if(!visible){this.waves?.trim(this.frame[15]);return}
        // The close reflection pass and the direct aerial view both
        // need the shallow spectra. Beyond this range the surface pass
        // integrates the full distribution of slopes in a pixel.
        const f=this.frame;
        const lagoon=f[15]<7900&&Math.hypot(f[20],f[22])<15500&&
            (f[15]<19||f[96]<=0||f[15]/f[96]*(f[199]>.5?.404:.926)<2.41);
        let raster=Boolean(this.motion&&this.waves);
        if(this.waveTime===t&&this.waveRaster===raster&&(!lagoon||
            (this.pondTime===t&&this.pondRaster===raster)))return;
        if(raster)raster=this.waves.solve(t,lagoon);
        if(!raster){
            this.bind('dynamics',this.tex.dynamics,g.TEXTURE_2D_ARRAY);
            if(lagoon&&(this.pondTime!==t||this.pondRaster)){
                const field=this.e.lagoonSurface(t);
                g.texSubImage3D(g.TEXTURE_2D_ARRAY,0,0,0,23,128,128,3,g.RGBA,g.UNSIGNED_BYTE,
                    new Uint8Array(this.memory,field,128*128*3*4));
            }
            if(this.waveTime!==t||this.waveRaster){
                const field=this.e.waveSurface(t);
                g.texSubImage3D(g.TEXTURE_2D_ARRAY,0,0,0,0,128,128,4,g.RGBA,g.UNSIGNED_BYTE,
                    new Uint8Array(this.memory,field,128*128*4*4));
            }
        }
        this.bind('dynamics',this.tex.dynamics,g.TEXTURE_2D_ARRAY);
        g.generateMipmap(g.TEXTURE_2D_ARRAY);
        this.waveTime=t;this.waveRaster=raster;
        if(lagoon){this.pondTime=t;this.pondRaster=raster}
    }
    distantWake(data){
        // The draw list is back to front. Take only a contiguous run
        // behind every other effect so alpha ordering cannot change.
        const f=this.frame,g=this.g;
        let count=0,nearest=Infinity,widest=0;
        for(let i=0;i<data.length&&data[i+6]===9;i+=12){
            const z=data[i]*f[8]+data[i+1]*f[9]+data[i+2]*f[10];
            const dz=data[i+7]*(data[i+8]*f[8]+data[i+9]*f[9]+data[i+10]*f[10]);
            // Use the same enclosing sphere as the fragment shader.
            const depth=z+.5*dz-Math.hypot(.5*data[i+7],data[i+3]);
            // Screen scale protects telephoto views even kilometres away.
            if(depth<Math.max(240,f[96]*.235)||data[i+3]*f[96]>depth*134)break;
            nearest=Math.min(nearest,depth);
            widest=Math.max(widest,data[i+3]*f[96]/depth);
            count++;
        }
        // Very thin trails have little overdraw and need single-pixel
        // coverage. The support radius is 2.41 times the density radius.
        if(count<6||widest<11)return 0;
        // This attachment is overwritten later when the bloom pyramid
        // is built. No extra render target or history buffer is needed.
        const layer=this.pyramid[0];
        this.target(layer);
        g.clear(g.COLOR_BUFFER_BIT);
        const u=this.use('wake');
        g.uniform2f(u.wakeSize,layer.w,layer.h);
        g.bindVertexArray(this.particleVAO);
        g.enable(g.BLEND);
        g.drawArraysInstanced(g.TRIANGLE_STRIP,0,4,count);
        g.disable(g.BLEND);
        this.bind('fxTex',layer.tex);
        g.uniform1f(this.use('resolveWake').nearestWake,nearest);
        this.quad('resolveWake',this.transparent);
        return count;
    }
    render(exposure=null){
        const g=this.g;
        const moving=!exposure&&this.ctrl[13]<3&&(this.dragging||this.ctrl[19]!==0);
        this.ctrl[1]=this.w/this.h;
        this.ctrl[2]=this.w;this.ctrl[3]=this.h;
        this.count=exposure?.iris?this.e.lensSample(exposure.lx,exposure.ly,
            exposure.iris,exposure.height,exposure.focus):this.e.sample(moving?1:0);
        if(exposure){
            if(!this.hdr)throw Error('A film exposure needs a floating point render target');
            if(!this.programs.integrate)this.makeProgram('integrate','integrate.frag');
            if(!this.negative)this.negative=this.makeTarget(this.w,this.h);
            this.frame[196]+=2*exposure.x/this.w;
            this.frame[197]+=2*exposure.y/this.h;
            this.frame[198]=exposure.phase;
            this.frame[199]=1+exposure.frame;
        }else this.frame.fill(0,196);
        if(this.meshes)this.meshes.prepare();
        this.waterWaves();
        const density=this.e.smokeVolume();
        if(this.frame[103]>0&&this.frame[107]===2)
            this.bind('smokeField',this.tex.smokeField,g.TEXTURE_3D);
        if(density){
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,88,56,120,g.RGBA,g.UNSIGNED_BYTE,
                new Uint8Array(this.memory,density,88*56*120*4));
        }
        if(this.frame[103]>0&&this.frame[107]===1)this.fluid.sample(this.ctrl[0]);
        this.startup.sample(this.ctrl[0]);
        g.bindBuffer(g.UNIFORM_BUFFER,this.ubo);g.bufferSubData(g.UNIFORM_BUFFER,0,this.frame);
        const indirect=this.e.illuminate();
        if(indirect){
            this.bind('indirect',this.tex.indirect,g.TEXTURE_3D);
            const values=new Float32Array(this.memory,indirect,14*24*56*4);
            this.probes?.set(values);
            g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,14,24,56,g.RGBA,
                this.probes?g.HALF_FLOAT:g.FLOAT,this.probeBits??values);
        }
        // Above the Cape the distant weather is a soft background.
        // Restore full pixel sampling for the bright limb seen from space.
        const altitude=this.frame[15];
        const aerial=moving&&altitude>8300&&altitude<100000&&
            (altitude<44000?this.cloudLayer:this.limbLayer);
        if(aerial){
            g.disable(g.BLEND);g.disable(g.DEPTH_TEST);
            this.bind('cloudMap',this.tex.cloudMap,g.TEXTURE_2D_ARRAY);
            this.bind('stormMap',this.tex.stormMap,g.TEXTURE_2D_ARRAY);
            this.quad('clouds',aerial);
        }
        g.disable(g.BLEND);g.enable(g.DEPTH_TEST);g.depthMask(true);
        g.depthFunc(g.LESS);g.clearDepth(1);
        g.enable(g.POLYGON_OFFSET_FILL);g.polygonOffset(1.51,1.);
        this.drawShadow(false,moving);
        if(this.frame[111]>0)this.drawShadow(true,moving);
        g.disable(g.POLYGON_OFFSET_FILL);
        // Submit opaque geometry first. Reverse depth is zero in the
        // background. Only uncovered samples need the atmospheric pass.
        this.target(this.msaa||this.main);
        g.depthFunc(g.GREATER);g.clearDepth(0);g.clear(g.DEPTH_BUFFER_BIT|g.COLOR_BUFFER_BIT);
        this.bind('stencils',this.tex.stencils);
        this.bind('scrubMap',this.tex.scrubMap);
        this.bind('surfaceMap',this.tex.surfaceMap);
        this.bind('indirect',this.tex.indirect,g.TEXTURE_3D);
        this.bind('wideShadow',this.padShadow.depth);
        this.bind('cloudMap',this.tex.cloudMap,g.TEXTURE_2D_ARRAY);
        this.bind('stormMap',this.tex.stormMap,g.TEXTURE_2D_ARRAY);
        this.bind('foilMap',this.tex.foilMap);
        this.bind('sonicMap',this.tex.sonicMap,g.TEXTURE_3D);
        this.drawScene();
        g.depthMask(false);g.depthFunc(g.EQUAL);
        if(this.frame[111]>0)this.bind('shadowMap',this.padShadow.depth);
        this.bind('turfMap',this.tex.turfMap);
        this.bind('districtMap',this.tex.districtMap);
        this.bind('shadeMap',this.tex.shadeMap);
        this.bind('lagoonMap',this.tex.lagoonMap);
        this.bind('regionMap',this.tex.regionMap);
        this.bind('nightMap',this.tex.nightMap);
        this.bind('dynamics',this.tex.dynamics,g.TEXTURE_2D_ARRAY);
        this.bind('weatherField',this.tex.weatherField,g.TEXTURE_3D);
        if(aerial){
            this.bind('cloudLight',aerial.light.tex);
            this.bind('cloudPass',aerial.pass.tex);
        }
        this.quad(aerial?'aerial':'sky',this.msaa||this.main);
        if(this.frame[15]>3800){
            g.enable(g.BLEND);
            if(this.frame[15]>52180&&this.frame[163]<.78){
                g.blendFunc(g.ONE,g.ONE);
                this.use('stars');g.bindVertexArray(this.stars);
                g.drawArrays(g.POINTS,0,this.numStars);
            }
            g.blendFunc(g.SRC_ALPHA,g.ONE_MINUS_SRC_ALPHA);
            this.bind('moonMap',this.tex.moonMap);
            this.use('moon');g.bindVertexArray(this.empty);
            g.drawArrays(g.TRIANGLE_STRIP,0,4);
            g.disable(g.BLEND);
        }
        if(this.frame[111]>0)this.bind('shadowMap',this.shadow.depth);
        this.bind('sonicMap',this.tex.sonicMap,g.TEXTURE_3D);
        g.depthMask(true);
        if((this.ctrl[0]>-3.35&&this.ctrl[0]<17.45)||(this.ctrl[0]>11824.5&&this.ctrl[0]<12736.7)){
            const bins=exposure?.ice||1;
            const split=this.msaa&&bins>1?2:1;
            if(split===2)g.enable(g.SAMPLE_COVERAGE);
            if(this.msaa)g.enable(g.SAMPLE_ALPHA_TO_COVERAGE);
            this.bind('wideShadow',this.padShadow.depth);
            const p=this.use('ice');g.bindVertexArray(this.particleVAO);
            g.depthFunc(g.GREATER);
            g.bindBuffer(g.ARRAY_BUFFER,this.puffBuffer);
            for(let i=0;i<bins*split;i++){
                const delta=((i+.5)/(bins*split)-.5)*(exposure?.step||0);
                const pieces=this.e.prepareIce(delta);
                if(!pieces)continue;
                if(split===2)g.sampleCoverage(.5,Boolean(i%2));
                g.uniform2f(p.shutterBin,Math.floor(i/split),bins);
                g.bufferSubData(g.ARRAY_BUFFER,0,new Float32Array(this.memory,this.e.getIce(),12*pieces));
                g.drawArraysInstanced(g.TRIANGLES,0,66,pieces);
            }
            if(this.msaa)g.disable(g.SAMPLE_ALPHA_TO_COVERAGE);
            if(split===2)g.disable(g.SAMPLE_COVERAGE);
        }
        g.disable(g.DEPTH_TEST);
        if(this.msaa){
            g.bindFramebuffer(g.READ_FRAMEBUFFER,this.msaa.fb);
            g.bindFramebuffer(g.DRAW_FRAMEBUFFER,this.main.fb);
            g.blitFramebuffer(0,0,this.w,this.h,0,0,this.w,this.h,g.COLOR_BUFFER_BIT|g.DEPTH_BUFFER_BIT,g.NEAREST);
        }
        this.bind('mainTex',this.main.tex);
        this.bind('depthTex',this.main.depth);
        this.target(this.transparent);
        g.clearColor(0,0,0,0);g.clear(g.COLOR_BUFFER_BIT);
        const puffs=this.e.preparePuffs();
        const spray=this.e.prepareWater();
        if(puffs||spray){
            // The sky pass uses the wide shadow unit for the lagoon.
            this.bind('wideShadow',this.padShadow.depth);
            if(this.ctrl[0]<8)this.vents.sample(this.ctrl[0]);
            const nodes=this.ctrl[0]>9&&this.ctrl[0]<198?this.e.wakeCount():0;
            if(nodes>1){
                this.bind('wakeCurve',this.tex.wakeCurve);
                // Only the positions change during a camera-only move.
                const rows=this.lastWakeTime===this.ctrl[0]?1:3;
                g.pixelStorei(g.UNPACK_ROW_LENGTH,512);
                g.texSubImage2D(g.TEXTURE_2D,0,0,0,nodes,rows,g.RGBA,g.FLOAT,this.wakeCurve);
                g.pixelStorei(g.UNPACK_ROW_LENGTH,0);
                this.lastWakeTime=this.ctrl[0];
            }
            // The Mach-one map and the staging volume are disjoint in
            // time. The former is rebound before object and heat passes.
            if(this.ctrl[0]>162.1&&this.ctrl[0]<166.91){
                if(!this.tex.stagingMap)this.volume('stagingMap',76,76,102,null,false);
                this.bind('stagingMap',this.tex.stagingMap,g.TEXTURE_3D);
                if(this.stageFieldTime!==this.ctrl[0]){
                    const address=this.e.stagingField();
                    if(address){
                        g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,76,76,102,g.RGBA,g.UNSIGNED_BYTE,
                            new Uint8Array(this.memory,address,76*76*102*4));
                        this.stageFieldTime=this.ctrl[0];
                    }
                }
            }
            g.blendFunc(g.ONE,g.ONE_MINUS_SRC_ALPHA);
            const data=new Float32Array(this.memory,this.e.getPuffs(),12*puffs);
            g.bindBuffer(g.ARRAY_BUFFER,this.puffBuffer);
            g.bufferSubData(g.ARRAY_BUFFER,0,data);
            if(spray)g.bufferSubData(g.ARRAY_BUFFER,puffs*48,new Float32Array(this.memory,this.e.getWater(),12*spray));
            const far=moving?this.distantWake(data):0;
            if(puffs+spray>far){
                this.use('particles');g.bindVertexArray(this.particleVAO);
                if(far)for(let i=0;i<3;i++)g.vertexAttribPointer(i,4,g.FLOAT,false,48,far*48+i*16);
                g.enable(g.BLEND);
                g.drawArraysInstanced(g.TRIANGLE_STRIP,0,4,puffs+spray-far);
                g.disable(g.BLEND);
                if(far)for(let i=0;i<3;i++)g.vertexAttribPointer(i,4,g.FLOAT,false,48,i*16);
            }
        }
        this.bind('fxTex',this.transparent.tex);
        this.bind('wideShadow',this.padShadow.depth);
        this.bind('eddyMap',this.tex.eddyMap,g.TEXTURE_3D);
        this.bind('gasTube',this.tex.gasTube);
        if(this.frame[55]>0&&this.gasTime!==this.ctrl[0]){
            g.texSubImage2D(g.TEXTURE_2D,0,0,0,384,5,g.RGBA,g.FLOAT,this.sections);
            this.gasTime=this.ctrl[0];
        }
        const preview=this.motion||this.ctrl[13]===0||(this.adaptive&&(this.ctrl[19]!==0||this.dragging));
        const volume=preview?this.scaledVolume:this.fullVolume;
        this.startup.bind();
        this.bind('carrierMap',this.tex.carrierMap,g.TEXTURE_3D);
        if(this.frame[55]>0&&this.frame[35]===1&&this.frame[43]<.084&&this.lastFanTime!==this.ctrl[0]){
            const field=this.e.aerosolField();
            if(field){
                g.texSubImage3D(g.TEXTURE_3D,0,0,0,0,112,112,96,g.RGBA,g.UNSIGNED_BYTE,
                    new Uint8Array(this.memory,field,112*112*96*4));
                this.lastFanTime=this.ctrl[0];
            }
        }
        if(this.frame[55]>0||this.frame[103]>0||(this.ctrl[0]>-4&&this.ctrl[0]<-1.5)){
            g.uniform1i(this.use('medium').interactive,moving?1:0);
            this.quad('medium',volume);
        }
        // Restore the pressure atlas after the high-altitude tracer pass.
        // Composition still needs it for refraction when seeking backwards.
        this.bind('sonicMap',this.tex.sonicMap,g.TEXTURE_3D);
        this.bind('nextTex',volume.tex);
        this.bind('lightTex',volume.optical);
        this.bind('dynamics',this.tex.dynamics,g.TEXTURE_2D_ARRAY);
        this.quad('compose',this.effects);
        let exposureImage=this.effects;
        if(exposure){
            // RGBA16F additive blending. Sum normalized radiance before
            // shutter-wide metering, diffusion, halation and print response.
            const p=this.use('integrate');
            g.uniform1f(p.flux,exposure.weight);
            this.bind('mainTex',this.effects.tex);
            if(!exposure.first){g.enable(g.BLEND);g.blendFunc(g.ONE,g.ONE);}
            this.quad('integrate',this.negative);
            g.disable(g.BLEND);
            if(!exposure.last)return;
            exposureImage=this.negative;
        }
        this.develop(exposureImage);
    }
    develop(exposureImage){
        const g=this.g;
        const u=this.use('bloom');
        let src=exposureImage;
        this.bind('nextTex',exposureImage.tex);
        for(let i=0;i<6;i++){
            g.uniform1i(u.mode,i===0?0:1);
            this.bind('mainTex',src.tex);
            src=this.pyramid[i];
            this.quad('bloom',src);
        }
        this.bind('mainTex',this.pyramid[4].tex);
        this.quad('meter',this.meter);
        this.bind('lightTex',this.meter.tex);
        this.use('bloom');g.uniform1i(u.mode,2);
        for(let i=4;i>=0;i--){
            this.bind('nextTex',this.pyramid[i].tex);
            this.bind('mainTex',src.tex);
            src=this.up[i];
            this.quad('bloom',src);
        }
        this.bind('mainTex',exposureImage.tex);
        this.bind('bloomTex',src.tex);
        this.bind('nextTex',this.up[2].tex);
        this.quad('post',null);
    }
}
