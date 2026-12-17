#pragma once
// Low temporary buildings and apron equipment beyond the main ramp.
// Shapes from the mobile service structure photographs, including
// S69-38660. The arrangement and individual vehicles are illustrative.
namespace Mesh {
inline void yardOffice(V p,int index){
    auto saved=base;
    constexpr double span[]={11.89,9.72,13.55,10.1,12.22,8.76,12.55};
    const double w=index==2||index==4?3.67:index%2?2.431:2.06;
    const double len=span[index]*.5;
    const double sill=index%3==0?.29:.602;
    const double top=sill+(index==2?3.339:index==3?2.948:2.69);
    const double h=top-sill;
    const Material coat(index==2?0xb1b7b5:index==1?0xddd5be:index==5?0xd3cfc3:0xeceae0,HANGAR);
    if(!detail)Sightlines::add(base*p,w*2.,len*2.,top+1.013);
    base=base.then(p);
    box({0.,sill+.5*h,0.},{2*w,h,2*len},coat);
    box({0.,top+.094,0.},{2*w+.32,.201,2*len+.38},index%3?cladding:plating);
    box({0.,sill-.086,0.},{2*w-.239,.188,2*len-.18},iron);
    for(int k=-1;k<=1;k+=2){
        V toe{w*k,sill,0.};
        box(toe,{.12,.189,2*len+.193},zinc);
        box(toe+Y*h,{.194,.112,2*len+.222},linen);
        for(int j=-1;j<=1;j++){
            V u=toe+Z*(j*(len-.338));
            box(u-X*(.25*k)-Y*(sill*.53),{.37,sill,.396},dock);
            if(detail)box(u+Y*(.5*h),{.115,h,.093},zinc);
        }
        box(Z*(k*len)+Y*(top-.728),{w*.829,.693,.103},index%3?iron:window);
    }
    // A shallow awning above the light side of the portable office.
    int count=index==4||index==2?5:4;
    const int door=(index*3+1)%count;
    for(int j=0;j<count;j++){
        double z=(2.*len-.94)*((j+.5)/count-.5);
        V q{w+.032,sill,z};
        if(j==door){
            box(q+Y*1.073,{.149,2.162,1.265},dock);
            box(q+Y*1.032+X*.086,{.136,2.041,1.132},index==1?ribSteel:coat);
            box(q+Y*1.502+X*.157,{.074,.599,.779},window);
            if(detail){
                int steps=sill<.35?1:3;
                for(int m=0;m<steps;m++)
                    box(q+X*(.321+.341*m)-Y*(sill*(m+.5)/steps),{.412,sill/steps,1.457},grid);
                V hand=q+Z*.722+Y*.93,end=hand+X*1.097-Y*sill;
                tube(hand,end,.043,zinc);
                tube(end,end-Y*.91,.043,zinc);
                box(q+Y*1.189+Z*.823,{.155,.434,.354},primer);
            }
        }else{
            if(j==(1+index)%count&&j%2==1)continue;
            V center=q+Y*1.484;
            box(center,{.136,1.038,1.58},iron);
            box(center+X*.064,{.127,.896,1.449},index==5?ribSteel:window);
            if(detail){
                box(center+X*.147,{.061,.942,.071},zinc);
                box(center+X*.147,{.069,.059,1.46},zinc);
            }
        }
        if(index==3||index==5||!detail)continue;
        V a=q+Y*2.224,b=a+X*(j==door?1.107:.69)-Y*.178;
        beam(a,b,1.864,.083,index%2?trim:cladding,Y);
        for(int k=-1;k<=1;k+=2){
            V end=Z*(k*.88);
            tube(a+end-Y*.43,b+end,.028,zinc,4);
        }
    }
    V ac{-.71,top+.445,(index%3-1)*.625*len};
    box(ac,{1.46,.515,1.368},dock);
    box(ac+Y*.274,{1.55,.071,1.422},trim);
    if(index==3||index==0||index==6){
        V a{-.25,top+.188,-len+.53};
        tube(a,a+Y*2.137,.133,zinc,6);
        cylinder(2.137,2.229,.36,plating,8,a);
    }
    if(detail&&index!=3){
        V p0{w+.412,.592,len+.211};
        box(p0,{.865,1.161,1.373},index%2?linen:primer);
        box(p0+Y*.59,{.943,.129,1.525},zinc);
        for(int k=-1;k<=1;k+=2){
            V a=p0+X*.44+Z*(k*.307);
            box(a,{.097,.891,.521},index%2?trim:vermilion);
            box(a+X*.063+Y*.218,{.073,.126,.196},iron);
        }
    }
    base=saved;
}
inline void workLamp(V p,int k){
    cylinder(0.,.593,.419,cement,7,p);
    tube(p,p+Y*8.446,.105,zinc,7);
    V a=p+Y*8.34,b=a+X*(1.871*k)+Y*.345;
    tube(a,b,.061,zinc,6);
    tube(a-Y*.96,b-X*(k*.682),.042,iron,5);
    box(b,{.858,.211,.453},plating);
    box(b-Y*.14,{.689,.122,.389},linen);
}
inline void yardServices(){
    yardOffice({221.,ground+.105,-304.},3);
    yardOffice({213.,ground+.105,-307.},1);
    workLamp({205.,ground+.105,-292.},1);
    workLamp({227.,ground+.105,-317.},-1);
    for(int i=0;i<7;i++){
        V p{109.42+(i%2)*2.481,ground+.099,(i<3?-82.:.0)+i*16.};
        yardOffice(p,i);
    }
    for(int k=-1;k<=1;k+=2){
        V a{105.241,ground+.103,k*31.11};
        V b{104.141,ground+.103,k*88.58};
        workLamp(a,1);workLamp(b,1);
        V mid=mix(a,b,.53);
        workLamp(mid,1);
        if(detail)for(int i=0;i<2;i++){
            V h=Y*(7.643-.393*i);
            cable(a+h,mid+h,-Y*(.84+i*.056),.034,carbon,7);
            cable(mid+h,b+h,-Y*(.93+i*.038),.036,carbon,7);
        }
        for(int j=0;j<3;j++){
            V p{119.463,ground+.098,k*(31.88+j*1.842)};
            box(p+Y*.728,{1.859,1.466,1.738},j==2?linen:cladding);
            box(p+Y*1.475,{1.973,.102,1.798},zinc);
            box(p+X*.938+Y*1.029,{.206,.51,.997},iron);
            box(p+Y*.247,{2.04,.227,1.92},pebble);
        }
        workLamp({139.51,ground,k*25.981},-1);
        workLamp({139.51,ground,k*88.78},-1);
    }
    // Small isolated groups of orange safety posts, drain covers and
    // weathered portable equipment. Keep the service roads open.
    for(int j=0;j<6;j++){
        V p{121.+.082*(j%2),ground+.096,-36.508+j*1.273};
        cylinder(0.,.957,.107,vermilion,7,p);
        cylinder(.602,.783,.114,linen,7,p);
    }
    for(int j=0;j<4;j++){
        V p{132.847,ground+.099,68.25+j*5.164};
        box(p+Y*.294,{2.926,.562,2.167},pebble);
        box(p+Y*.603,{2.963,.145,2.207},trim);
        for(int i=0;i<2;i++){
            V a=p+X*(i-.5)*1.35+Y*1.271;
            tube(a-Z*1.036,a+Z*1.036,.571,j==0?ribSteel:linen,11,true);
        }
    }
}
} // namespace Mesh
