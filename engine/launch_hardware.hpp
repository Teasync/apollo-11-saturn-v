#pragma once
// Included from complex.hpp, after the shared stand materials are declared.
namespace Mesh {
constexpr Material gunmetal(0x393f44,STEEL),aluminized(0xd5cdc1,FILM),
    faded(0x93362a,STEEL),protect(0x958c77,DECK),cableBlack(0x293034,CABLE),
    cover(0xbfb8a7,STEEL),enclosure(0xdddbce,PAINT);
inline void shroud(V q,double r,double from,double end,double width,Material m){
    // Bent sheet about a horizontal pin, rolled bead at the front lip.
    int segments=detail>1?21:detail?13:6;
    V side=Z*(width*.5);
    auto at=[&](double a){return q+V{cos(a),sin(a),0.}*r;};
    for(int i=0;i<segments;i++){
        V a=at(lerp(from,end,double(i)/segments)),b=at(lerp(from,end,double(i+1)/segments));
        face(a+side,b+side,b-side,a-side,m);
        for(int j=-1;j<=1;j+=2){
            triangle(q+side*j,a+side*j,b+side*j,m.dim(.86));
            if(detail)tube(a+side*j,b+side*j,.024,steel,4);
        }
    }
    tube(at(from)-side,at(from)+side,.042,zinc,6,true);
    tube(at(end)-side,at(end)+side,.042,zinc,6,true);
}
// The pedestal is fixed to the launcher. Only the balanced horizontal
// carrier beam and the curved visor above it move.
inline void mastBase(){
    box({0.,.12,0.},{2.09,.367,2.16},girder);
    box({0.,.36,0.},{1.713,.18,1.84},gunmetal);
    for(int k=-1;k<=1;k+=2){
        V a{.0,.0,.785*k};
        box(a+Y*.58,{1.668,.27,.266},steel);
        box(a+Y*2.198,{1.4,3.318,.089},cover);
        box(a+Y*3.948,{1.733,.58,.344},zinc);
        box(a+Y*4.103,{1.683,.263,.365},gunmetal);
        tube(tailJoint+a-Z*.216,tailJoint+a+Z*.216,.213,zinc,12,true);
        for(int j=-1;j<=1;j+=2){
            V p=a+X*(j*.678)+Y*.36;
            V q=a+X*(j*.501)+Y*6.656;
            beam(p,q,.159,.147,linen);
            beam(a+Y*4.295+X*(j*.594),a+Y*6.461-X*(j*.508),.097,.11,steel);
            if(detail){
                tube(p+X*(.2*j),p+Y*2.798,.077,steel);
                V foot=p-X*(.227*j)+Y*.18;
                tube(foot,foot+Y*.362,.06,iron,8,true);
                for(int l=0;l<4;l++){
                    V b=p+Y*(.556+l*.807);
                    tube(b,b+Z*(.125*k),.061,plating,6,true);
                }
            }
        }
        box(a+Y*5.46,{1.329,.183,.158},zinc);
        box(a+Y*6.554,{1.488,.21,.221},steel);
        tube(hoodPivot+Z*(.66*k),hoodPivot+Z*(1.091*k),.126,iron,9,true);
        if(detail){
            box(a+Y*1.961+Z*(k*.064),{.95,1.671,.043},plating);
            box(a+Y*1.961+Z*(k*.09),{.882,1.596,.029},linen);
            box(a+Y*2.493+Z*(k*.113),{.32,.135,.015},faded);
            tube(a+Y*3.55+X*.652,a+Y*6.563+X*.532,.043,gunmetal,6);
        }
    }
    shroud(hoodPivot,.842,-.23,1.838,1.424,enclosure);
    for(int j=-1;j<=1;j+=2){
        box({.78,2.21,.375*j},{.257,3.27,.42},zinc);
        for(int k=0;k<3;k++){
            V foot{1.17,.23,j*(.178+k*.228)};
            V point{.617,3.72,j*(.182+k*.17)};
            cable(foot,point,{.764,.108,.084*j},k==0?.116:.069,k==0?steel:seal,detail?9:5);
        }
        beam({-.682,.464,.627*j},{-.682,3.799,.627*j},.064,.163,dock);
    }
    box({-.653,1.615,0.},{.11,2.46,1.36},iron);
}
inline void tailCarrier(){
    // All points lie in mast axes, Y is vertical and -X faces the skin.
    V a=tailJoint;
    box(a-X*.18,{4.423,.536,1.084},protect);
    box(a-X*1.116+Y*.30,{2.784,.14,1.13},cover);
    box(a+X*1.671-Y*.116,{.927,.656,1.258},iron);
    box(a-X*2.427,{.183,.922,1.142},gunmetal);
    box(a-X*2.556,{.161,.861,.985},cover);
    for(int j=-1;j<=1;j+=2){
        V along=Z*(j*.536);
        beam(a+along-X*2.446,a+along+X*2.053,.114,.086,steel);
        beam(a+along-X*2.348-Y*.245,a+along-Y*.245,.109,.109,iron);
        for(int k=0;k<3;k++){
            V p=a+Z*(j*.222)+Y*((k-1)*.274);
            tube(p-X*2.604,p-X*2.901,k==1?.131:.096,k==2?trim:iron,8,true);
            if(detail)tube(p-X*2.69,p-X*2.738,.144,steel,8);
        }
    }
}
inline void tailVisor(){
    shroud(hoodPivot,.911,.565,2.291,1.844,linen);
    if(detail)for(int j=-1;j<=1;j+=2){
        V a=hoodPivot+Z*(.931*j);
        tube(a-Z*.071,a+Z*.071,.171,dock,12,true);
        tube(a-Z*.092,a+Z*.092,.09,steel,6,true);
    }
}
// Wide ribs support the vehicle up to the bottom of the thrust skirt.
// Outboard shield and release linkage are distinct animated meshes.
inline void holdStand(){
    box({-.307,.149,0},{2.691,.338,2.43},gunmetal);
    box({-.29,.356,0},{2.43,.22,2.18},protect);
    for(int k=-1;k<=1;k+=2){
        V p=Z*(k*1.016);
        beam(p+V{.982,.261,0.},p+V{-1.144,3.169,0.},.521,.186,iron);
        beam(p+V{-.624,.31,0.},p+V{-1.841,3.075,0.},.273,.164,dock);
        beam(p+V{.771,.297,0.},p+V{-.901,2.568,0.},.22,.24,girder);
        V a=linkPin+p,b=shoePivot+p;
        beam(p+V{-.49,.361,.0},a,.465,.24,plating);
        beam(p+V{-.21,.403,.0},p+V{-.131,1.775,.0},.37,.206,iron);
        beam(a,b,.358,.177,gunmetal);
        beam(a,p+V{-1.15,.261,.0},.347,.223,steel);
        tube(a-Z*.168,a+Z*.168,.217,steel,10,true);
        tube(b-Z*.174,b+Z*.174,.192,steel,10,true);
        if(detail){
            V q=p+Z*(k*.096);
            for(int i=0;i<5;i++){
                V foot=q+V{-.85+.424*i,.35,0.};
                beam(foot,q+V{-1.548+.132*i,2.943,0.},.128,.114,steel);
                tube(foot,foot+Y*.192,.078,zinc,6,true);
            }
            tube(linkPin+q,linkPin+q+Z*(k*.116),.093,iron,7,true);
            tube(shoePivot+q,shoePivot+q+Z*(k*.113),.084,iron,7,true);
        }
    }
    beam({.994,.398,.0},{-1.076,3.13,0.},.183,2.126,protect);
    box({-1.43,2.834,0},{.924,.409,1.891},steel);
    box({-.878,1.36,0.},{.75,1.78,1.679},iron);
}
inline void holdArm(){
    for(int k=-1;k<=1;k+=2){
        V p=Z*(k*.614),a=linkPin+p,b={-2.768,3.237,p.z};
        beam(a,b,.643,.398,plating);
        beam(a+X*.41,b+X*.232-Y*.16,.38,.294,iron);
        tube(b-Z*.236,b+Z*.236,.137,trim,12,true);
        if(detail){
            V o=mix(a,b,.38);
            tube(o-Y*.489+X*.217,o+Y*.303-X*.09,.143,steel,8);
            tube(o-Y*.884+X*.294,o,.071,trim,9);
        }
    }
    box({-2.62,3.237,0.},{.953,.384,1.943},steel);
    box({-2.761,3.431,0.},{.648,.111,1.601},gunmetal);
    cylinder(3.451,3.488,.419,silver,12,{-2.864,0.,.0});
}
inline void holdCover(){
    shroud(shoePivot,.83,.046,1.61,2.144,cover);
    box(shoePivot+V{.33,.796,0.},{.642,.097,2.176},plating);
}
} // namespace Mesh
