#pragma once
// LM-5 in the launch configuration. The forward hatch faces local +X
// during construction. Rotate the assembly into its adapter at the end.
namespace Mesh {
constexpr Material copperFilm(0xffad76,KAPTON),copperShadow(0xe49057,KAPTON),
    yellowFilm(0xffdf76,GOLD),silverFilm(0xece5dd,VAPOR_FILM);

// Large, taut sheets stretch between the four seams. Gather excess
// width into alternating triangular pleats. Scatter a few intermediate
// tucks along each ridge so they don't read as parallel corrugations.
// Finer, unresolved folds use the filtered sheet normal in the shader.
inline void gathered(V a,V b,V c,V d,Material m,double height,int seed){
    if(detail<2){face(a,b,c,d,m);return;}
    Rng rnd{hash32(11239+seed*17)};
    V n=(b-a).cross(d-a).unit();
    constexpr int cols=8,rows=5;
    V p[rows+1][cols+1];
    double foot[cols+1],crown[cols+1],bend[cols+1];
    for(int j=0;j<=cols;j++){
        foot[j]=(j+rnd.get(-.316,.316))/cols;
        crown[j]=(j+rnd.get(-.344,.344))/cols;
        bend[j]=rnd.get(-.041,.041);
    }
    for(int i=0;i<=rows;i++){
        double v=double(i)/rows;
        double bow=4.*v*(1.-v);
        for(int j=0;j<=cols;j++){
            double u=lerp(foot[j],crown[j],v)+bow*bend[j];
            bool side=j==0||j==cols;
            if(side)u=double(j)/cols;
            double y=v+rnd.get(-.067,.067)*bow;
            double fold=j%2?rnd.get(.361,.885):rnd.get(.021,.232);
            if(!side&&i==2&&rnd.get()<.43)fold*=.218;
            V f=mix(mix(a,b,u),mix(d,c,u),y);
            p[i][j]=f+n*(side?0.:height*fold*bow);
            if(!i||!j)continue;
            V x=p[i-1][j-1],z=p[i-1][j],w=p[i][j],q=p[i][j-1];
            if((x-w).len2()<(q-z).len2()){
                triangle(x,z,w,m);triangle(x,w,q,m);
            }else{
                triangle(x,z,q,m);triangle(z,w,q,m);
            }
        }
    }
}

// Wrapping continues over the joint between the footpad and inner
// cylinder. This skirt is crimped around the ball joint.
inline void boot(V a,V b,double r0,double r1,Material m,int seed){
    auto prev=base;
    V axis=b-a;
    base=base.then(a,Basis::along(axis));
    int n=detail>1?24:12;
    double length=axis.len();
    if(detail<2)frustum(0,length,r0,r1,m,n);
    else{
        Rng rnd{hash32(5571+seed)};
        for(int i=0;i<=6;i++)for(int j=0;j<=n;j++){
            double u=double(i)/6;
            double t=u+rnd.get(-.062,.062)*sin(PI*u);
            double r=lerp(r0,r1,t);
            double q=(j%n)*TAU/n;
            double f=.023*sin(9*q+3*t)+.049*sin(13*q-9*t)+.116*sin(t*PI);
            double delta=(j==n||!j)?0.:rnd.get(-.066,.066);
            double h=(j==n||!j)?u:t;
            double radius=(j==n||!j)?lerp(r0,r1,u)*(1.+.116*sin(u*PI)):r*(1.+f);
            int v=vert(polar(q+delta,radius,length*h),
                (polar(q+delta*3.)+Y*((r0-r1)/length+.187*cos(q*7.+u*32.))).unit(),m);
            if(i&&j)quad(v-n-2,v-1,v,v-n-1);
        }
    }
    base=prev;
}
inline void stowedLeg(int index){
    auto prev=base;
    base=prev.then({},Basis::around(Y,-index*PI*.5));
    constexpr V pinTop{2.735,87.587,0},pad{1.868,85.078,0};
    V rod=(pinTop-pad).unit(),cross=Z.cross(rod);
    for(int j=-1;j<=1;j+=2){
        V back={1.922,87.647,j*.627};
        V front={2.082,86.262,j*.636};
        V pivot=mix(pad,pinTop,.357)+Z*(j*.091);
        tube(back,pinTop,.056,copperShadow,8);
        tube(pivot,front,.072,silverFilm,8);
        tube(pivot,back,.047,copperShadow,8);
        tube(pinTop,front,.043,copperFilm);
        tube(front,back,.039,amber);
        ellipsoid(pivot,{.092,.079,.087},anodized,8,4);
        if(detail){
            tube(front,mix(front,pivot,.52),.081,index?yellowFilm:silverFilm,8);
            tube(back,mix(back,pinTop,.53),.062,foil,8);
            for(int k=1;k<5;k++){
                V p=mix(front,pinTop,.192*k);
                tube(p,p+Y*.044,.056,blackWrap,6);
            }
        }
    }
    tube(pinTop,pad,.083,blackWrap,10,true);
    tube(pad+rod*.466,pinTop,.104,copperShadow,14);
    boot(pad+rod*.049,pad+rod*.269,.139,.087,yellowFilm,index);
    tube(pad+rod*.264,pad+rod*.857,.09,blackWrap,12);
    tube(pad+rod*.872,pad+rod*1.223,.109,index?copperFilm:mylar,12);
    boot(pad+rod*.776,pad+rod*.98,.081,.12,copperFilm,index+12);
    tube(pad+rod*1.211,pinTop,.12,silverFilm,12);
    ellipsoid(pinTop,{.12,.118,.126},foil,10,5);
    box({2.74,87.565,0},{.127,.142,.23},zinc);
    if(detail){
        tube({2.778,87.6,-.113},{2.778,87.6,.113},.051,silver,10,true);
        for(int k=0;k<8;k++){
            V p=mix(pad,pinTop,.34+.09*k);
            tube(p,p+rod*.029,.126,k%3==0?pin:copperFilm,10,true);
        }
        cable(pinTop+Z*.082,pad+rod*.343+Z*.068,cross*.071,.011,carbon,8,4);
        if(index!=0){
            // Contact probes folded back against the leg.
            V p=pad+rod*.058+Z*.094;
            tube(p,p+rod*1.64,.017,silver);
            tube(p+rod*1.59,p+rod*1.71,.031,brass,7);
        }
    }
    auto saved=base;
    base=base.then(pad,Basis::along((Y*.766-X*.643).unit()));
    // Stowed footpad, convex lower face and a shallow recessed pan.
    frustum(-.093,-.082,.188,.314,tin,32);
    frustum(-.082,-.049,.314,.415,tin,32);
    frustum(-.049,.023,.415,.463,silverFilm,32);
    frustum(.023,.089,.463,.474,yellowFilm,32);
    cap(-.093,.19,0,tin,32,true);
    cap(.087,.476,.445,yellowFilm,32);
    frustum(-.052,.087,.149,.445,yellowFilm,32,0,TAU,true);
    cylinder(-.051,.107,.147,yellowFilm,12);
    if(detail){
        torus(Y*.088,.465,.018,yellowFilm,32,4);
        for(int j=0;j<8;j++)
            tube(polar(j*PI*.25,.14,-.017),polar(j*PI*.25,.44,.084),.013,foil,4);
    }
    base=saved;
    if(index==0){
        V start=pad+rod*.61-cross*.209;
        V top=pinTop-cross*.038+rod*.045;
        for(int j=-1;j<=1;j+=2){
            V width=Z*(j*.274);
            tube(start+width,top+width,.023,tin);
            tube(top+width,top+width+cross*.077+Y*.154,.025,silver);
            tube(start+width,start+cross*.223,.031,steel);
            tube(top+width,pinTop,.025,zinc);
            tube(start+width+rod*.99,start+cross*.209+rod*.99,.029,zinc);
        }
        for(int j=0;j<9;j++){
            V p=mix(start,top,j/9.);
            tube(p-Z*.267,p+Z*.267,.023,satin,8);
        }
        V flag0=start+Z*.337+rod*.54,flag1=top+Z*.337;
        tube(flag0,flag1,.044,satin,10,true);
        if(detail){
            for(int k=0;k<5;k++){
                V point=mix(flag0,flag1,.095+k*.203);
                tube(point,point+rod*.032,.049,silver,10);
                tube(point,point-Z*.062,.013,steel);
            }
            for(int k=0;k<9;k++){
                V p=mix(start,top,k/9.);
                for(int j=-1;j<=1;j+=2){
                    V end=p+Z*(j*.249);
                    tube(end,end+Z*(j*.026),.029,zinc,6);
                }
            }
        }
        V porch{1.998,87.902,0};
        obb(porch,X*.452,Y*.046,Z*.415,tin);
        for(int j=-1;j<=1;j+=2){
            tube(porch+Z*(j*.406),pinTop,.024,anodized);
            tube(porch+X*.449+Z*(j*.41),{1.673,88.332,j*.366},.019,silver);
        }
        if(detail)for(int i=0;i<9;i++)box(porch+Y*.059+X*(i*.094-.354),{.024,.028,.85},steel);
    }
    base=prev;
}
inline void landingStage(){
    // Eight foil-covered equipment bays around the descent engine.
    double r=2.155;
    frustum(86.032,87.811,r,r,blackWrap,8,-PI/8.);
    cap(86.036,1.985,.699,silverFilm,16,true);
    cap(87.808,2.008,0,cinder,16);
    for(int i=0;i<8;i++){
        double a=i*PI*.25;
        V out=polar(a),right=out.cross(Y),p=out*1.996+Y*86.923;
        V u=right*.826,v=Y*.875;
        // The vertical black thermal shields are on the diagonal
        // equipment bays. The front quadrants carry separate markings
        // along their lower edge (AS11-44-6574 through 6578).
        if(i%2){
            wrapped(p,v,u,blackWrap,.068,7);
            V q=p+out*.056;
            V w=right*.782,h=Y*.822;
            if(i==7){
                // MESA on the forward right as seen from outside.
                wrapped(q,h,w,cinder,.049,6);
                wrapped(q+out*.027-Y*.147,Y*.579,w*.944,blackWrap,.057,6);
                V l=q+w-out*.014;
                gathered(l-v-right*.179,l-v-right*.373,l+v-right*.638,l+v,copperShadow,.129,i);
            }else if(i==1){
                // The large loose outer sheet on the opposite bay. A
                // tucked edge runs on a diagonal above the flag.
                gathered(q+w-h,q-w-h,q-w+h,q+w+h,copperFilm,.159,i);
                V k=q+out*.148;
                gathered(k+w+Y*.116,k-w*.346-Y*.156,k-w*.754+h,k+w+h,blackWrap,.046,44);
                tube(k+w+Y*.116,k-w*.346-Y*.156,.009,bronze,5);
            }else if(i==5){
                wrapped(q,h,w,blackWrap,.061,7);
                for(int j=0;j<3;j++){
                    V k=q+Y*(-.522+j*.456)+out*.022;
                    tube(k+w,k-w,.006,pin,4);
                }
            }else{
                // Scientific equipment bay and the two door seams.
                wrapped(q+w*.504,h,w*.491,blackWrap,.039,6);
                wrapped(q-w*.504,h,w*.491,cinder,.042,6);
                tube(q+h,q-h,.014,pin,5);
                V edge=q+out*.034+Y*.579;
                gathered(edge+w-Y*.143,edge-w*.714-Y*.143,edge-w*.714+Y*.113,
                         edge+w+Y*.113,copperShadow,.057,172);
            }
            if(i==1||i==7){
                V c=q+out*(i==1?.14:.062)+Y*(-.546)+right*(i==1?-.118:.127);
                bool flag=i==1;
                double halfWidth=flag?.326:.294,halfHeight=flag?.179:.188;
                // The letters and flag face forward, with a thin
                // retaining lip instead of the CSM's red lettering.
                obb(c,right*(halfWidth+.009),Y*(halfHeight+.008),out*.007,flag?brass:cinder);
                plaque(c+out*.009,-right*halfWidth,Y*halfHeight,flag?FLAG:LM_NAME);
            }
            if(detail){
                tube(q+w-h,q+w+h,.01,copperShadow,5);
                tube(q-w-h,q-w+h,.011,pin,5);
                tube(q+w-h,q-w-h,.014,copperShadow,5);
                for(int j=-1;j<=1;j+=2){
                    V end=q+w*j+Y*.371+out*.058,mid=q-w*(.394*j)+Y*.693+out*.068;
                    tube(end,mid,.009,anodized,4);
                    tube(end,p+Y*.823+u*.623*j,.011,zinc,4);
                    for(int k=0;k<6;k++){
                        V a=q+w*(.983*j)+Y*(.638-.253*k)+out*.011;
                        obb(a,right*.029,Y*.019,out*.008,k==0?silverFilm:copperShadow);
                    }
                }
            }
        }else{
            // Full-depth gussets and straps draw the aluminized
            // polyimide into a fan behind the two diagonal trusses.
            V q=p+out*.017;
            V mid=q-u*.221+out*.063;
            gathered(q+u-v,mid-v,mid+v+u*.29,q+u+v,copperFilm,.164,71+i);
            gathered(mid-v,q-u-v,q-u+v,mid+v+u*.29,copperFilm,.113,79+i);
            if(detail){
                for(int j=-1;j<=1;j+=2){
                    V end=q+u*(.967*j)+out*.032;
                    V joint=q+right*(.114*j)-Y*.541+out*.169;
                    tube(end-v,joint,.031,copperShadow,6);
                    V edge=end+Y*.781;
                    tube(edge,joint,.028,copperShadow);
                    tube(joint,p-v+out*.124,.022,silverFilm);
                }
                V t=q+out*.124+Y*.713;
                gathered(t+u-Y*.144,t-u-Y*.119,t-u+Y*.149,t+u+Y*.147,blackWrap,.056,12+i);
                tube(t-u+Y*.149,t+u+Y*.147,.017,black,6);
            }
        }
        tube(p-u-v,p-u+v,.029,copperShadow);
        tube(p+v+u,p+v-u,.037,i%2?blackWrap:copperShadow);
        tube(p-v+u,p-v-u,.034,copperFilm);
        if(detail){
            V inner=Y*86.026+out*.672,outer=p-v-Y*.092+out*.087;
            V rim=out*1.511+Y*85.964;
            // AS11-44-6573 shows the silver ring with copper blankets
            // beyond it. Flip the winding to put the folds on the outside.
            gathered(inner+right*.28,inner-right*.28,rim-right*.626,rim+right*.626,
                     silverFilm,.067,109+i);
            gathered(rim+right*.626,rim-right*.626,outer-u*1.04,outer+u*1.04,
                     copperFilm,.128,119+i);
            gathered(outer+u*1.04,outer-u*1.04,p-v-u,p-v+u,copperShadow,.054,127+i);
            tube(rim-right*.626,rim+right*.626,.025,silverFilm,5);
            tube(outer-u*1.04,outer+u*1.04,.023,copperShadow,6);
            cable(inner,p-v+u*.13,-Y*.138+right*.087,.012,black,6);
            tube(p+v-u,inner+Y*1.777-right*.289,.023,zinc);
        }
        // Flat upper side of each descent-stage facet.
        face(p+v-u,p+v+u,Y*87.816+out*.747+right*.31,Y*87.816+out*.747-right*.31,i%2?pin:foil);
    }
    // Uncovered flight configuration. The pre-launch handling
    // cover in the April KSC images is absent in AS11-44-6574.
    frustum(85.329,85.949,.754,.509,Material(0x403b36,GRAPHITE),48);
    frustum(85.329,86.149,.728,.377,black,48,0,TAU,true);
    cap(85.329,.758,.724,zinc,48,true);
    torus(Y*85.831,.584,.058,pin,32,6);
    torus(Y*85.939,.704,.105,silverFilm,32,6);
    if(detail){
        for(int j=0;j<3;j++)torus(Y*(85.386+.211*j),.735-.0835*j,.006,iron,36,5);
        box({-.994,85.946,.171},{.637,.202,.611},blackWrap);
        tube({-.994,85.916,.171},{-.994,85.74,.171},.279,foil,14,true);
        for(int i=0;i<8;i++){
            V p=polar(i*TAU/8.,.88,85.938);
            tube(p,p+Y*.246,.093,u32(i)%3?amber:zinc,9);
        }
    }
    for(int i=0;i<4;i++)stowedLeg(i);
}

#include "eagle_deck.hpp"

// The insulation over the forward hatch is a rounded, partly bronze
// shield with two unequal circular patches, visible in AS11-44-6590.
inline void forwardHatch(V hatch){
    constexpr Material cover(0x887462,SHIELD),patch(0x362c2b,SHIELD);
    box(hatch-X*.106,{.198,1.365,.998},sable);
    box(hatch,{.079,.862,.873},blackWrap);
    V d=hatch+X*.069;
    auto corner=[&](int k,double r){
        int j=k/6;
        double az=j*(PI*.5)+(k%6)*(PI*.1);
        return d+Y*((j<2?.288:-.288)+r*sin(az))+Z*((j==0||j==3?.313:-.313)+r*cos(az));
    };
    for(int k=0;k<24;k++){
        V a=corner(k,.092),b=corner((k+1)%24,.092);
        triangle(d,b,a,cover);
        face(a,b,b-X*.047,a-X*.047,steel);
        if(detail){
            tube(a,b,.009,satin,5);
            if(k%2)rivet(corner(k,.071)+X*.001,X,.006,satin);
        }
    }
    for(int j=-1;j<=1;j+=2){
        V p=d+Z*(j*.392)+Y*(j*.064);
        double r=j>0?.137:.211;
        V last;
        for(int i=0;i<=20;i++){
            double az=PI*i/20.;
            V v=p+X*.002+Y*(r*cos(az))-Z*(j*r*sin(az));
            if(i){
                triangle(p+X*.002,v,last,j>0?copperFilm:patch);
                if(detail)tube(last,v,.004,j>0?brass:carbon,4);
            }
            last=v;
        }
        if(j>0)tube(p+X*.002-Z*.067,p+X*.012-Z*.067,.031,bronze,10,true);
        if(detail){
            box(d-Z*.403+Y*(j*.239),{.053,.091,.053},bronze);
            box(d+Z*.397+Y*(j*.276),{.064,.053,.057},zinc);
            V k=d+X*.003+Z*(j*.119)+Y*(j*.029);
            for(int i=0;i<2;i++){
                // Tiny bars of reflective tape bound the restraint straps.
                box(k+Y*(.039*i),{.003,.012,.106+.046*i},satin);
            }
            for(int i=0;i<8;i++)rivet(d+X*.002+Y*(j*.361)+Z*(.28-.08*i),X,.007,tin);
            tube(d+Y*.384+Z*(.062*j),d+Y*.384+Z*(.173*j),.024,pin,6);
        }
    }
}
inline void cabinFront(){
    tube({-.643,89.273,0},{1.524,89.273,0},1.196,mylar,16,true);
    V hatch{1.671,89.033,0};
    forwardHatch(hatch);
    // Central bridge, docking light and optical window.
    V low{1.762,89.463,0},high{1.524,90.413,0};
    V nose=(X+Y*.25).unit();
    thinSkin(low-Z*.317,high-Z*.371,high+Z*.371,low+Z*.317,canvasShield,.006);
    V port=mix(low,high,.464);
    tube(port,port+nose*.026,.137,anodized,24,true);
    tube(port+nose*.021,port+nose*.032,.103,vitreous,24,true);
    torus(port+nose*.03,.096,.009,nickel,24,5,nose);
    if(detail){
        V top=mix(low,high,.854)-Z*.181;
        tube(top,top+nose*.025,.061,black,18,true);
        torus(top+nose*.025,.061,.006,steel,18,4,nose);
        boltRing(port+nose*.041,nose,.152,.008,12,steel);
        for(int j=-1;j<=1;j+=2){
            seam(low+Z*(.311*j),high+Z*(.364*j),nose,.095,.005,satin);
            V corner=mix(low,high,.477)+Z*(.241*j);
            tube(corner,corner+nose*.024,.023,pin,10,true);
            tube(corner+nose*.023,corner+nose*.03,.015,trim,10,true);
        }
    }
    for(int sign=-1;sign<=1;sign+=2){
        double d=sign;
        V f=Z*d;
        Material side=sign>0?sable:Material(0xbeb3a0,SHIELD);
        V a=low+f*.305,b=high+f*.367,c{1.573,89.611,d*1.274};
        V bottom{1.51,88.61,d*1.071},chin{1.54,88.208,d*.475};
        V shoulder{1.113,90.11,d*.982};
        V bridge{1.667,89.437,d*.5};
        triangle(a,b,c,pin);
        triangle(c,b,shoulder,side);
        triangle(c,shoulder,{.702,89.286,d*1.313},blackWrap);
        triangle(a,c,bridge,sable);
        V latch{1.68,88.494,d*.498};
        thinSkin(c,bridge,latch,bottom,side,.009);
        if(detail){
            V h=(bridge-c).cross(bottom-c).unit()*sign;
            if(h.x<0.)h=-h;
            V l=mix(bridge,latch,.524)+h*.011,r=mix(c,bottom,.524)+h*.011;
            seam(c+h*.008,bridge+h*.008,h,.093,.006,tin);
            seam(l,r,h,.069,.005,tin);
            seam(c,bottom,h,.089,.006,zinc);
            if(sign>0)seam(mix(bridge,latch,.877)+h*.011,mix(c,bottom,.877)+h*.011,h,.093,.005,tin);
            V valve=mix(l,r,sign>0?.663:.524)-Y*.167;
            tube(valve-h*.014,valve+h*.028,.059,iron,10,true);
            ellipsoid(valve+h*.032,{.063,.048,.051},satin,10,5);
            V blk=mix(l,r,.12)-Y*.243+h*.009;
            if(sign>0)obb(blk,h*.014,Y*.152,f*.081,anodized);
        }
        triangle(bottom,chin,{1.68,88.494,d*.498},side);
        face(chin,bottom,{.165,88.247,d*1.053},{.16,88.143,d*.298},blackWrap);
        face(bottom,c,{.61,89.462,d*1.314},{.065,88.237,d*.996},side);
        V center=(a+b+c)/3.;
        a=mix(a,center,.197)+X*.019;b=mix(b,center,.239)+X*.019;c=mix(c,center,.221)+X*.019;
        triangle(a,b,c,lens);
        tube(a,b,.021,trim);tube(a,c,.026,black);tube(c,b,.021,pin);
        if(detail){
            tube(high+f*.377,low+f*.319,.014,tin);
            tube(low+f*.317,c,.012,tin);
            tube(chin,bottom,.012,bronze);
            V h={1.733,88.679,d*.476};
            tube(h,h+Y*.691,.019,amber);
            tube(h+Y*.581,h+Y*.655+f*.164,.022,satin);
            box({1.694,88.437,d*.438},{.131,.076,.129},amber);
            for(int k=1;k<8;k++){
                V m=mix(bridge,bottom,k*.117);
                tube(m,m+X*.017,.012,tin,5,true);
            }
            cable(chin,bridge,f*.168+X*.173,.019,amber,6,4);
        }
    }
    wrapped({1.43,88.286,0},Y*.244,Z*.54,cinder,.017);
    box({1.49,88.447,0},{.31,.149,1.03},blackWrap);
    tube({1.793,88.474,-.49},{1.793,88.474,.49},.031,foil);
    for(int i=0;i<4;i++){
        V p=polar(i*PI*.5+.79,1.498,87.759);
        tube(p,p+Y*.749,.106,foil,10,true);
        tube(p+Y*.148,p+Y*.316,.132,black,8,true);
    }
}
inline void ascentBays(){
    box({-.687,89.405,0},{1.713,2.438,1.818},mylar);
    box({-1.427,89.295,0},{.634,2.177,2.524},cinder);
    // Aft equipment rack, with faceted heat shields above and below.
    V rear{-1.765,89.313,0};
    wrapped(rear,Z*1.21,Y*.989,blackWrap,.051);
    for(int j=-1;j<=1;j+=2){
        V z=Z*j;
        V corner=rear+z*1.192;
        face(corner+Y*.998,corner+Y*.998-z*1.198,{-1.211,90.71,0},{-1.211,90.71,j*1.046},tin);
        face(corner-Y*.98,corner-Y*.98-z*1.198,{-1.446,88.021,0},{-1.446,88.021,j*1.14},anodized);
        V top{-.109,90.614,1.383*j},aft{-1.674,90.287,1.249*j};
        V back{-1.767,88.423,1.274*j},tip{-.876,88.266,1.858*j};
        V cheek{.021,89.823,1.925*j};
        V lip{-.734,90.368,1.667*j};
        face(top,lip,aft,{-1.209,90.717,j*.883},satin);
        triangle(aft,back,lip,anodized);
        triangle(back,lip,tip,tin);
        triangle(lip,cheek,tip,j<0?cinder:khaki);
        triangle(top,lip,cheek,j<0?tin:cinder);
        V tank=j<0?V{.204,89.153,-1.406}:V{.408,89.013,1.424};
        V dims=j<0?V{.831,.941,.793}:V{.821,.795,.672};
        ellipsoid(tank,dims*.878,pin,12,7);
        V A=tank+z*dims.z,B=tank+X*.761+Y*.124+z*.341,C=tank-X*.421-Y*.421+z*.628;
        V D=tank-X*.218+Y*.682+z*.511,E=tank+X*.514-Y*.559+z*.41;
        // Close the forward side of each tank fairing around the curved
        // tank. The bare pressure vessel stays behind this flat skin.
        V F=tank+X*.876+Y*.041+z*.113;
        V G=tank+X*.523+Y*.615+z*.339;
        V U=tank-X*.276-Y*.677+z*.252;
        V low=tank-Y*.781+X*.161;
        V link{1.511,88.612,j*1.071};
        V peak{1.573,89.611,j*1.274};
        triangle(A,B,D,j>0?tin:sable);
        triangle(B,D,G,j>0?sable:tin);
        triangle(F,B,G,sable);
        triangle(F,E,B,sable);
        triangle(link,E,F,j>0?sable:tin);
        triangle(peak,link,F,j>0?sable:tin);
        triangle(peak,G,F,sable);
        triangle(C,U,E,sable);triangle(U,low,E,anodized);
        triangle(link,E,low,sable);
        if(detail){
            seam(B,G,z,.076,.006,steel);
            seam(E,F,X,.087,.005,steel);
            seam(F,G,X,.077,.006,tin);
            seam(U,E,-Y,.071,.006,steel);
        }
        triangle(A,D,C,tin);triangle(A,B,E,j>0?cinder:mylar);
        triangle(A,C,E,anodized);
        triangle(C,U,tip,sable);
        triangle(B,D,tank+Y*.777,j>0?blackWrap:satin);
        triangle(D,cheek,tip,anodized);
        V out={.067,89.95,j*1.551};
        obb(out,X*.51,Y*.383,Z*.274,j<0?blackWrap:tin);
        face(out+X*.508+z*.275+Y*.379,out-X*.508+z*.275+Y*.379,top-X*.337,top+X*.477,j>0?blackWrap:satin);
        if(detail){
            tube(D,A,.017,zinc);tube(A,C,.021,tin);tube(A,E,.022,khaki);
            tube(top,lip,.017,steel);tube(lip,aft,.029,zinc);
            tube(tip,lip,.016,tin);tube(cheek,lip,.019,trim);
            cable(tip,lip,X*.076+z*.072,.016,foil,8);
            box(rear-X*.054+z*.548,{.043,1.872,.793},j>0?tin:anodized);
            for(int k=0;k<5;k++){
                V a=rear-X*.081+z*.564+Y*(.747-.377*k);
                box(a,{.032,.307,.721},k==3?cinder:iron);
                tube(a-z*.33,a+z*.33,.014,zinc);
            }
            V b={-.211,89.934,j*1.863};
            tube(b,b+z*.086,.143,pin,16,true);
            torus(b+z*.077,.148,.019,silver,18,5,z);
            cable(out+z*.344,cheek,X*.236+z*.119,.021,amber,7);
        }
        for(int k=-1;k<=1;k+=2){
            double theta=atan2(double(j),double(k));
            V center=polar(theta,2.162,89.347);
            // Silver insulation booms, four quad housings, and black
            // blast deflectors over the gold descent stage.
            V inner=polar(theta,1.355,89.376);
            tube(inner,center,.137,foil,10,true);
            quadThruster(center,theta,.766);
            V out=polar(theta),right=out.cross(Y);
            V shield=polar(theta,2.157,88.316);
            V shieldEdge=shield+out*.338-Y*.171;
            V strut=shield-out*.326+Y*.213;
            V hw=right*.452;
            thinSkin(strut-hw,strut+hw,shieldEdge+hw*.83,shieldEdge-hw*.83,sable,.007,6);
            face(shieldEdge+hw*.83,shieldEdge-hw*.83,shieldEdge-hw*.83-Y*.036,
                 shieldEdge+hw*.83-Y*.036,pin);
            if(detail){
                cable(inner+Y*.119,center+Y*.089,right*.118,.027,mylar);
                for(int s=-1;s<=1;s+=2){
                    tube(shieldEdge+hw*(s*.804),inner-Y*.341,.014,tin);
                    tube(shieldEdge+hw*(s*.804),inner-Y*.968,.014,tin);
                    tube(shieldEdge+hw*(s*.828),strut+hw*s,.008,steel,4);
                }
                tube(shieldEdge+hw*.831,shieldEdge-hw*.831,.011,iron);
            }
        }
    }
}

inline void lunar(){
    Pose prev=base;
    base=prev.then({},Basis::around(Y,PI));
    landingStage();
    cabinFront();
    ascentBays();
    dockingDeck();
    base=prev;
}
} // namespace Mesh
