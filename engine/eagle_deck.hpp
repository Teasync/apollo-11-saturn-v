#pragma once
// Included inside namespace Mesh. The approach view in AS11-36-5313
// and the seam profiles on plates 17–20 of the LM-5 Structures handout
// distinguish the painted shields from smooth, polished tunnel covers.
constexpr Material canvasShield(0xd5cfc1,SHIELD),nickel(0xd2d5d3,POLISHED),
    vitreous(0x473d39,POLISHED),sable(0x1e1b1b,SHIELD);

// The exposed face of a headed washer. Small facets remain visible
// when a row of rivets passes through the specular lobe.
inline void rivet(V p,V n,double radius,Material paint){
    if(detail<2)return;
    V x=perp(n),z=n.cross(x);
    int k=vert(p+n*(radius*.524),n,paint);
    for(int i=0;i<6;i++){
        V a=x*cos(i*PI/3.)+z*sin(i*PI/3.);
        vert(p+a*radius,(n+a*.844).unit(),paint);
    }
    for(int i=0;i<6;i++)tri(k,k+1+i,k+1+(i+1)%6);
}
inline void seam(V a,V b,V normal,double pitch=.098,double radius=.009,Material paint=anodized){
    if(!detail)return;
    V v=b-a;
    double length=v.len();
    V t=normal.cross(v).unit();
    beam(a,b,.019,.0046,paint,normal);
    int n=int(mx(1.,flr(length/pitch+.5)));
    if(detail>1)for(int i=0;i<n;i++){
        V p=a+v*((i+.5)/n)+normal*.0033;
        rivet(p,normal,radius,i%5?tin:carbon);
        if(pitch<.061)rivet(p+t*.018,normal,radius*.79,tin);
    }
}
// Geometry carries the long ripples and tension at the fasteners.
// The shorter creases are shaded in object space in the fragment pass.
inline void thinSkin(V a,V b,V c,V d,Material m,double height=.011,int count=13){
    if(!detail){face(a,b,c,d,m);return;}
    V n=(b-a).cross(d-a).unit();
    int N=detail==1?4:count;
    double phase=(a.x+.31*b.z)*5.18+a.y*3.176;
    auto surface=[&](double u,double v){
        V p=mix(mix(a,b,u),mix(d,c,u),v);
        double l=sin(PI*u)*sin(PI*v);
        double warp=sin(7.*u-5.*v+phase)+.74*sin(15.*v+18.*u);
        double buckle=.38*sin(16.*u+6.*v+phase+warp)+.29*sin(14.*v-11.*u+phase*1.92)
                +.21*sin(23.*v+14.*u+phase*.81-warp);
        double ripple=sin(25.*u-24.*v+phase+warp)*(1.-l);
        return p+n*(height*(buckle+.41*ripple)*root(mx(0.,l)));
    };
    for(int j=0;j<=N;j++)for(int i=0;i<=N;i++){
        double u=i/double(N),v=j/double(N);
        V p=surface(u,v);
        V du=surface(mn(1.,u+.026),v)-surface(mx(0.,u-.026),v);
        V dv=surface(u,mn(1.,v+.026))-surface(u,mx(0.,v-.026));
        int k=vert(p,du.cross(dv).unit(),m,u,v);
        if(i&&j)quad(k-N-2,k-N-1,k,k-1);
    }
}

inline void captureFunnel(){
    // Recess the cone inside the roof, preserving the physical latch
    // plane used by the docking dynamics. The probe can enter the hole.
    constexpr double edge=91.28;
    frustum(90.76,91.155,.668,.59,pin,56);
    frustum(91.155,91.242,.592,.523,steel,56);
    frustum(91.242,91.265,.523,.509,nickel,56);
    cap(91.263,.513,.471,satin,56);
    torus(Y*91.252,.498,.028,nickel,56,8);
    cap(91.241,.484,.459,iron,56);
    frustum(socketY,funnelLip,socketRadius,.46,Material{0x292d32,STEEL},56,0,TAU,true);
    frustum(socketY-.09,socketY,socketRadius,socketRadius,steel,36,0.,TAU,true);
    cap(socketY-.09,socketRadius,0,pin,36);
    if(!detail)return;
    torus(Y*91.151,.592,.018,iron,48);
    torus(Y*socketY,.082,.0078,tin,36);
    torus(Y*(edge-.019),.482,.006,carbon,48);
    boltRing(Y*91.128,Y,.611,.012,32,brass);
    for(int i=0;i<12;i++){
        double a=i*TAU/12.;
        V d=polar(a);
        tube(d*.607+Y*91.13,d*.523+Y*91.23,.009,anodized,5);
        rbox(a,.547,91.222,.044,.033,.057,steel);
        if(detail>1)for(int j=0;j<4;j++)
            rivet(polar(a+(j-.66)*.128,.502,91.266),Y,.0062,iron);
    }
}
inline void approachTarget(){
    // Optical target clocked to the left of the drogue in the CM view.
    V q={.033,90.977,-1.467};
    tube(q-Y*.496,q,.13,steel,12);
    box(q,{.503,.067,.497},sable);
    q+=Y*.035;
    tube(q,q+Y*.01,.217,ivory,40,true);
    tube(q+Y*.009,q+Y*.012,.142,pin,32,true);
    for(int sign=-1;sign<=1;sign+=2){
        box(q+Y*.015+X*(sign*.168),{.105,.009,.031},pin);
        box(q+Y*.015+Z*(sign*.168),{.031,.009,.105},pin);
        tube(q+X*(sign*.191),q+Y*.139,.0095,nickel,6);
        tube(q+Z*(sign*.197),q+Y*.135,.008,steel,6);
        if(detail){
            for(int i=0;i<4;i++){
                double f=sign*(.021+.032*i);
                rivet(q+X*f+Y*.018,Y,.0089,ivory);
                rivet(q+Z*f+Y*.018,Y,.0089,ivory);
            }
        }
    }
    torus(q+Y*.135,.122,.013,pin,32);
    torus(q+Y*.134,.108,.004,tin,32);
    tube(q+Y*.136-Z*.126,q+Y*.136+Z*.126,.005,satin);
    tube(q+Y*.139-X*.126,q+Y*.139+X*.126,.005,pin);
}

inline void upperShields(){
    constexpr double h=91.105,side=.707,x0=-1.076,x1=1.018;
    constexpr double left=-1.207,right=1.292;
    // From the circular cutout at the docking tunnel to the corners of
    // the centre cover. Leave the interior open all the way to the latch.
    int N=detail>1?80:32;
    for(int i=0;i<N;i++){
        V a=polar(i*TAU/N),b=polar((i+1)*TAU/N);
        V pa=a*(side/mx(mag(a.x),mag(a.z))),pb=b*(side/mx(mag(b.x),mag(b.z)));
        V innerA=Y*(h+.011)+a*.588,innerB=Y*(h+.011)+b*.588;
        face(innerA,innerB,pb+Y*h,pa+Y*h,canvasShield);
        if(detail>1){
            rivet(Y*(h+.011)+a*.625,Y,.007,steel);
            if(i%10==4)rivet(Y*(h+.012)+a*.649,Y,.009,zinc);
        }
    }
    auto p=[](double x,double z){return V{x,91.105,z};};
    thinSkin(p(x0,-side),p(x0,side),p(-side,side),p(-side,-side),canvasShield,.008);
    thinSkin(p(side,-side),p(side,side),p(x1,side),p(x1,-side),canvasShield,.006);
    for(int j=-1;j<=1;j+=2){
        V end=p(x0,j*side),start=p(x1,j*side);
        double z=j<0?left:right;
        V aft{x0,90.94,z},fwd{x1,90.927,z},low{-.052,90.673,j*1.38};
        V aftBase{-1.212,90.719,1.054*j};
        V frontBase{.891,90.43,1.153*j};
        thinSkin(end,start,fwd,aft,canvasShield,.014,18);
        face(aft,aftBase,low,fwd,j==1?canvasShield:anodized);
        triangle(fwd,low,frontBase,canvasShield);
        face(aftBase,aft,end,{aftBase.x,aftBase.y,end.z},canvasShield);
        V peak{1.482,90.657,j*.623};
        V old{1.457,90.45,j*.37};
        face(start,fwd,frontBase,peak,j==1?sable:canvasShield);
        face(peak,frontBase,{1.113,90.11,j*.982},old,j<0?cinder:canvasShield);
        if(detail){
            seam(end,start,Y,.109,.011,steel);
            seam(aft,fwd,Y,.16,.009,tin);
            seam(start,peak,Y,.081,.008,nickel);
            tube(aftBase,aft,.011,silverFilm,5);
            tube(peak,old,.008,silverFilm,6);
            for(int k=0;k<3;k++){
                V t=mix(end,start,.128+.341*k);
                box(t+Y*.007+Z*(.016*j),{.036,.009,.047},k==1?cinder:anodized);
            }
            V a=mix(end,aft,.794),b=mix(start,fwd,.794);
            V u=(b-a).unit(),v=(aft-end).unit()*j;
            for(int k=0;k<3;k++)panel(mix(a,b,.161+.319*k)+Y*.017,u*.037,v*.026,tin);
        }
    }
    face({-1.212,90.717,-side},{-1.212,90.717,side},p(x0,side),p(x0,-side),canvasShield);
    if(detail){
        seam(p(x0,-side),p(x0,side),Y,.082,.01,anodized);
        seam({-1.212,90.717,-1.054},{-1.212,90.717,1.054},Y,.083,.01,tin);
    }
}
inline void overheadWindow(){
    // Recessed observation window, just to the left of the central
    // optical fairing. A thin horizontal highlight on the inner panes.
    V center{1.166,90.932,-.827};
    V longitudinal=V{1.,-.396,0.}.unit(),right=V{-.081,-.204,1.}.unit();
    V n=right.cross(longitudinal).unit();
    auto rim=[&](V p,double w,double h,double depth,Material mat){
        obb(p,longitudinal*h,right*w,n*depth,mat);
    };
    rim(center,.147,.246,.031,canvasShield);
    rim(center+n*.031,.118,.211,.016,pin);
    rim(center+n*.049,.096,.179,.008,bronze);
    rim(center+n*.057,.086,.167,.006,Material{0x231922,GLASS});
    if(detail){
        for(int j=-1;j<=1;j+=2){
            V a=center+right*(j*.134)+n*.032;
            seam(a-longitudinal*.23,a+longitudinal*.23,n,.063,.007,nickel);
            tube(center+n*.066+right*(j*.06)-longitudinal*.139,
                 center+n*.066+right*(j*.06)+longitudinal*.127,.0034,copper,4);
        }
        for(int i=-2;i<=2;i++)
            tube(center+n*.066+longitudinal*(i*.038)-right*.06,
                 center+n*.066+longitudinal*(i*.038)+right*.06,.0023,bronze,4);
    }
}
inline void opticalFairing(){
    // Rounded central shell over the crew station. Rows of fasteners
    // are explicit geometry so their shadows survive a grazing view.
    constexpr int strips=4;
    int panels=detail==2?22:detail==1?10:7;
    auto p=[](double t,double a){
        double x=.949+t*.781;
        double height=90.733-.151*t;
        double halfWidth=.626-.054*t;
        return V{x,height+(.434-.006*t)*cos(a),sin(a)*halfWidth};
    };
    // Flared black shield joining the inner ring to the polished
    // housing. Its overlapping metal edge stands clear of the roof.
    V frontA{1.069,91.116,-.317},frontB{1.069,91.116,.317};
    V rearA{.573,91.123,-.23},rearB{.573,91.123,.23};
    thinSkin(frontA,rearA,rearB,frontB,sable,.004,10);
    if(detail){
        seam(frontA,rearA,Y,.068,.006,carbon);
        seam(frontB,rearB,Y,.068,.006,carbon);
    }
    for(int k=0;k<strips;k++){
        double u=k/double(strips),v=(k+1.)/strips;
        for(int i=0;i<panels;i++){
            double a=PI*(i/double(panels)-.5),b=a+PI/panels;
            V na=V{.108,cos(a)*1.39,sin(a)}.unit(),nb=V{.108,cos(b)*1.39,sin(b)}.unit();
            Material m=k==0?sable:vitreous;
            int base=vert(p(u,a),na,m);vert(p(u,b),nb,m);
            vert(p(v,b),nb,m);vert(p(v,a),na,m);
            quad(base,base+1,base+2,base+3);
            if(k==0)triangle({.949,90.736,0.},p(0,a),p(0,b),sable);
            if(k==strips-1)triangle({1.73,90.587,.0},p(1.,a),p(1.,b),sable);
            if(detail){
                if(k==0||k==strips-1){
                    V q=p(k==0?0.:1.,a),r=p(k==0?0.:1.,b);
                    tube(q,r,.009,silverFilm,5);
                }
                if(detail>1){
                    tube(p(v,a),p(v,b),.0037,anodized,4);
                    for(int j=0;j<2;j++){
                        double angle=lerp(a,b,.25+j*.5);
                        V mid=V{.108,cos(angle)*1.39,sin(angle)}.unit();
                        rivet(p(v-.014,angle)+mid*.003,mid,.0073,nickel);
                        if(k<3)rivet(p(v+.014,angle)+mid*.003,mid,.0067,satin);
                    }
                }
            }
        }
    }
    for(int j=-1;j<=1;j+=2){
        V a{.949,90.733,.626*j},b{1.73,90.582,.572*j};
        face(a,b,{1.47,90.387,.443*j},{.724,90.311,1.112*j},j<0?tin:blackWrap);
        if(detail)seam(a,b,Z*j,.076,.01,silverFilm);
    }
    V scope{1.383,91.012,0.},direction=V{.384,1.,0.}.unit();
    tube(scope-direction*.053,scope+direction*.157,.089,vitreous,20,true);
    V rim=scope+direction*.157;
    tube(rim-direction*.008,rim+direction*.006,.084,pin,28,true);
    if(detail){
        torus(rim,.09,.008,tin,26,6,direction);
        tube(rim+direction*.006,rim+direction*.01,.065,lens,20,true);
    }
    overheadWindow();
}

inline void foldedAntennas(){
    // The rendezvous antenna sits almost edge-on to the approaching
    // command module. Its receiver and pivot are visible in AS11-36-5313.
    V pivotPoint={1.851,90.753,0.};
    tube({1.639,90.708,0.},pivotPoint,.114,sable,12,true);
    tube(pivotPoint-Z*.386,pivotPoint+Z*.386,.042,steel,10,true);
    dish(pivotPoint,(X*.985+Y*.173).unit(),.366,sable,nickel,.278);
    for(int j=-1;j<=1;j+=2){
        V support=pivotPoint+Z*(.267*j);
        V end={1.067,91.011,.53*j};
        tube(support,support+Z*(.091*j),.078,anodized,12,true);
        tube(end,support,.028,silverFilm,6);
        if(detail){
            tube(end,{1.64,90.811,.413*j},.016,tin,6);
            tube(support+Y*.038, {1.711,90.94,.219*j},.024,pin,8);
        }
    }
    V a{-.036,90.996,.831},b{-.13,90.593,2.142};
    tube(a-Y*.17,b-Y*.216,.067,blackWrap,10);
    tube(a-Y*.11,b+X*.004,.066,silverFilm,10,true);
    tube({.507,90.55,1.267},b,.039,silverFilm,10);
    dish(b,(-X*.184+Z*.933-Y*.475).unit(),.329,sable,tin,.244);
    if(detail){
        cable(a,b,Z*.009+X*.056,.013,amber,9);
        tube(a-Y*.274,a,.088,silverFilm,10,true);
        ellipsoid(a,{.088,.038,.079},tin,12,6);
        for(int i=1;i<12;i++){
            V p=mix(a-Y*.11,b,i/12.);
            torus(p,.069,.008,i%3?zinc:copper,12,4,(b-a+Y*.11).unit());
        }
    }
    V root={.756,90.736,-1.117},tip={.63,90.631,-2.143};
    tube(root,tip,.021,silverFilm,6);
    tube(root-Y*.188,tip,.014,steel);
    tube(tip-X*.314,tip+X*.359,.012,trim,6);
    if(detail){
        V f=tip+Z*.171;
        cable(root,f,X*.034+Y*.046,.013,amber,7,5);
        tube(f-X*.249,f+X*.252,.009,steel,5);
        tube(tip,tip+Y*.083,.027,cinder,8,true);
    }
}

inline void dockingDeck(){
    upperShields();
    captureFunnel();
    approachTarget();
    opticalFairing();
    foldedAntennas();
}
