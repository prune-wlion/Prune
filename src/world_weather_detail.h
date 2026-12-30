#pragma once
#include "world_types.h"
#include <cmath>

namespace prune::world::pane {
// Each of eight skies owns three separate rotations. Index 0 keeps the
// original action for that sky and cast. A new episode starts at a
// context-dependent offset; every alternative then gets a turn.
constexpr unsigned detailCount=50;
constexpr unsigned detailId(Weather w,unsigned group,unsigned index){
    return !index?0:index==3?(w==Rain?49:50):6*(unsigned(w)-1)+2*group+index;
}
constexpr unsigned count(Weather sky,unsigned group){
    return group==2&&(sky==Rain||sky==Moonlight)?4:3;
}
template<class History>
inline unsigned char choose(History& runs,Weather sky,unsigned group,unsigned seed){
    constexpr unsigned bits=sizeof(History);
    const unsigned shift=(unsigned(sky)-1)*bits,mask=(1u<<bits)-1;
    const unsigned last=(runs>>shift)&mask,n=count(sky,group);
    const unsigned index=(last?last:seed+unsigned(sky))%n;
    runs=History((runs&~(mask<<shift))|((index+1)<<shift));
    return static_cast<unsigned char>(detailId(sky,group,index));
}
inline const wchar_t* detailName(unsigned id){
    constexpr const wchar_t* lines[]={
        L"",
        L"Prune 用绿球在雨点落下的地方画了两圈涟漪。",
        L"Prune 把绿球停在三处，等每一滴雨追上来。",
        L"zy 把触手收在一起，悄悄听了一阵雨。",
        L"zy 躲过一滴想象中的雨水，忍不住又探出来。",
        L"zy 连拍两下，Prune 的绿球跟着弹了一下。",
        L"Prune 把绿球当成小伞，zy 也往伞下挤了挤。",
        L"Prune 试着让绿球迎风走直线，第二次才稳住。",
        L"Prune 用绿球绕过头顶，从另一边找回了平衡。",
        L"zy 先按住一边的触手，又赶紧换了另一边。",
        L"zy 跟风比谁先停下，最后多晃了一小下。",
        L"zy 看着风来的方向挪了挪重心，Prune 过了一拍才跟上。",
        L"Prune 举着绿球试风，zy 在背风的一侧蜷成了团。",
        L"Prune 盯着一片叶子，学它在空中翻了个面。",
        L"Prune 让绿球贴着地面走了一圈，替落叶找地方歇脚。",
        L"zy 试着把一片想象中的叶子从一边翻到另一边。",
        L"zy 想起风里那片打旋的叶子，抬起触手又藏好。",
        L"zy 跟丢了落叶，Prune 用绿球指出它飘走的方向。",
        L"Prune 让绿球左右摇摆，zy 等它停稳才抬起触手。",
        L"Prune 举起绿球和窗外的雪花比大小，眯眼看了一阵。",
        L"Prune 把几粒想象中的雪推到一起，轻轻压了压。",
        L"zy 试着用一只触手量刚落下的雪，埋进去，又拔了出来。",
        L"zy 从左边开始抖掉想象中的雪，右边却又落了一点。",
        L"Prune 举起绿球指了指雪花，zy 顺着它的指点接住了空气。",
        L"zy 试着把自己团成雪球，Prune 拿绿球比了比才笑起来。",
        L"Prune 在流星经过的地方比划了一条长长的尾巴。",
        L"Prune 把绿球藏在身侧，静静等第二道光。",
        L"zy 瞥到星光，一边的触手还举着，另一边已经慢慢落下。",
        L"zy 追着光往低处看，差一点忘了把触手收回来。",
        L"Prune 先指向天边，zy 跟着望去，两只又偷偷对视。",
        L"zy 用触手比划星光转瞬消失的样子，Prune 让绿球慢慢重走了一遍。",
        L"Prune 拿绿球当尺子，沿彩虹的边量了三次。",
        L"Prune 让绿球在彩虹两端来回穿针，最后停在最高处。",
        L"zy 顺着颜色一层一层向上舒展开。",
        L"zy 眯起眼斜着看，彩虹仿佛跟着它歪了一点。",
        L"Prune 在低处起笔，zy 用一边的触手接上了另一头。",
        L"zy 越看越仰头，Prune 把绿球降下来提醒它。",
        L"Prune 用绿球挡住一点亮光，又挪开看看还在不在。",
        L"Prune 让绿球悬在身侧，等萤光靠近再轻轻晃它。",
        L"zy 追着明暗时伸时缩，末了轻轻眨了一下眼。",
        L"zy 追着低处的光，两边的触手围成一个小窝。",
        L"zy 学萤火虫连闪两下，Prune 用绿球迟了一拍才答上。",
        L"Prune 领着一点光从两只中间掠过，zy 忙把身体缩了下去。",
        L"Prune 把绿球绕到身后，用自己的影子试了一次月食。",
        L"Prune 把绿球当成床头灯，慢慢把它放低。",
        L"zy 打了个长长的哈欠，刚举起的触手也软了下来。",
        L"zy 的脑袋向一边沉了两次，最后一下被自己惊醒。",
        L"Prune 轻摇绿球哄睡，zy 一边打拍子一边闭上了眼。",
        L"zy 嫌月色太亮，Prune 挪过绿球替它遮了一会儿。",
        L"zy 偷偷补了一声雨点，吓得 Prune 差点把绿球举过头。",
        L"Prune 先做了一个深呼吸，zy 靠近一点，和它一同慢慢吐气。",
    };
    return id<std::size(lines)?lines[id]:L"";
}

// Beat and point are the same volume-safe envelopes as the original
// window scores. All distances are in local body radii. A window cue
// only drives a look or a small accent, never an unsupported translation.
template<class Pose,class Point,class Beat,class Ease>
inline void detail(unsigned id,Pose& r,bool zy,float u,float signal,float trace,float fall,
                   float side,Point point,Beat beat,Ease ease){
    constexpr float pi=3.14159265f;
    switch(id){
    case 1:{ // Two surface rings, the second settling lower.
        float touch=beat(.12f,.29f,.44f),sink=beat(.48f,.62f,.82f);
        float a=4*pi*ease((u-.24f)/.53f),rad=.89f*beat(.19f,.43f,.83f);
        r.pupil=-.78f*(touch+sink);r.lift=-.55f*touch;r.nod=-.6f*sink;
        r.lean=.49f*rad*std::cos(a);r.smile=.66f*beat(.68f,.78f,.91f);
        point(.28f+rad*std::cos(a),-.21f+.17f*ease((u-.13f)/.21f)+.24f*rad*std::sin(a),
              1.24f+.28f*rad*std::sin(a),.14f*touch);break;
    }
    case 2:{
        float a=ease((u-.18f)/.11f),b=ease((u-.40f)/.12f),c=ease((u-.64f)/.15f);
        float tap=beat(.16f,.27f,.38f)+beat(.39f,.5f,.61f)+beat(.62f,.73f,.87f);
        r.lean=.56f*(a-2*b+c);r.nod=-.76f*tap;r.wide=.23f*signal;r.pupil=-.55f*c;
        point(1.03f-1.98f*a+.12f*trace,1.42f-.47f*a-.75f*b-.70f*c,1.07f,.19f*tap);break;
    }
    case 3:{
        float listen=beat(.12f,.35f,.82f),echo=beat(.49f,.58f,.71f);
        r.left=-.84f*listen+.63f*echo;r.right=-.83f*beat(.2f,.43f,.86f);
        r.close=.95f*listen-.25f*echo;r.lean=-.8f*listen+.57f*echo;r.tuck=.56f*listen;
        r.lift=-.31f*listen+.39f*echo;r.look=.38f*echo;break;
    }
    case 4:{
        float crouch=beat(.19f,.32f,.56f),check=beat(.45f,.66f,.85f);
        r.left=.83f*crouch;r.right=.97f*check;r.tuck=.71f*crouch;
        r.lean=-.9f*crouch+.76f*check;r.lift=-.87f*crouch+.77f*check;
        r.close=.87f*crouch;r.wide=.32f*check;r.pupil=-.42f*fall;break;
    }
    case 5:{
        float first=beat(.13f,.23f,.33f),second=beat(.26f,.36f,.47f),echo=beat(.4f,.55f,.74f);
        r.follow=zy?echo:.71f*(first+second);
        if(zy){r.left=first;r.right=second;r.lift=-.66f*(first+second);r.lean=.76f*side*echo;r.wide=.28f*echo;}
        else{r.nod=-.38f*second;r.lift=.71f*echo;r.smile=.74f*beat(.65f,.78f,.9f);
            point(side*(.96f+.16f*echo),.06f-.54f*second+1.12f*echo,1.13f,.22f*echo);}
        break;
    }
    case 6:{
        float offer=beat(.11f,.47f,.88f),hide=beat(.32f,.59f,.92f);
        r.follow=.57f*offer;r.lean=side*(zy?.86f*hide:.58f*offer);
        if(zy){r.left=.89f*hide;r.right=-.66f*hide;r.close=.83f*hide;r.tuck=.63f*hide;r.lift=-.43f*hide;}
        else{r.lift=.58f*offer;r.look=.43f*side*hide;point(side*(.15f+1.13f*offer),1.06f+.35f*offer,.93f,.2f*offer);}
        break;
    }
    case 7:{
        float start=beat(.1f,.28f,.45f),retry=beat(.36f,.56f,.84f),bend=beat(.24f,.39f,.53f);
        r.lean=-.78f*start+.74f*bend-.45f*retry;r.close=.67f*bend;r.nod=-.46f*bend;
        point(.21f+.68f*start-1.28f*bend+.87f*retry,1.04f+.12f*signal+.32f*bend,
              1.12f,.21f*retry);break;
    }
    case 8:{
        float a=pi*ease((u-.17f)/.54f),brace=beat(.51f,.69f,.86f);
        r.lean=.88f*brace-.62f*std::sin(a);r.close=.74f*brace;r.lift=-.67f*brace;
        point(1.17f*std::cos(a),.26f+1.09f*std::sin(a),1.03f-.44f*std::sin(a),.08f*brace);break;
    }
    case 9:{
        float a=beat(.07f,.28f,.64f),b=beat(.32f,.62f,.86f);
        r.left=-.93f*a+.53f*b;r.right=-.86f*b+.46f*a;
        r.lean=.91f*(a-b);r.lift=-.63f*(a+b);r.nod=-.38f*b;r.look=.73f*(b-a);break;
    }
    case 10:{
        float rock=std::sin(7*pi*(u-.14f))*beat(.11f,.27f,.88f),stop=beat(.69f,.8f,.9f);
        r.close=.77f*beat(.17f,.42f,.65f);r.lean=.94f*rock+.36f*stop;r.tuck=.56f*stop;r.wide=.26f*stop;
        r.left=.95f*rock;r.right=-.95f*rock;r.lift=-.43f*std::abs(rock)+.48f*stop;break;
    }
    case 11:{
        float lean=zy?beat(.11f,.31f,.56f):beat(.27f,.47f,.73f);
        float rest=beat(.62f,.79f,.91f);
        r.lean=.88f*lean-.38f*rest;r.follow=zy?.58f*rest:.68f*beat(.12f,.26f,.41f);
        if(zy){r.left=-.85f*lean;r.right=.94f*lean;r.lift=-.57f*lean;r.smile=.79f*rest;}
        else{r.lift=.43f*lean;r.close=.78f*lean;point(-1.09f+.21f*lean,.48f-.68f*lean,1.05f,.17f*rest);}
        break;
    }
    case 12:{
        float flag=beat(.09f,.36f,.74f),curl=beat(.28f,.54f,.81f),check=beat(.65f,.76f,.89f);
        r.follow=zy?.7f*flag:.74f*check;
        if(zy){r.lean=.69f*side*curl;r.tuck=.78f*curl;r.close=.87f*curl;r.left=-.86f*curl;
            r.right=.87f*check;r.lift=-.61f*curl+.48f*check;}
        else{r.lift=.84f*flag;r.look=-.56f*flag;
            point(1.1f-(.88f+.28f*trace)*flag,.24f+1.2f*flag,1.03f,.15f*check);}
        break;
    }
    case 13:{
        float flip=ease((u-.29f)/.29f),pause=beat(.31f,.42f,.54f);
        r.look=.8f*(1-2*flip);r.lean=.84f*(2*flip-1);r.close=.94f*pause;r.lift=-.64f*pause;
        point(1.17f*std::cos(pi*flip),-.17f-.53f*std::sin(pi*flip),1+.22f*pause,.19f*pause);break;
    }
    case 14:{
        float sweep=2*pi*ease((u-.17f)/.54f),pat=beat(.69f,.77f,.88f);
        r.pupil=-.98f;r.lean=.76f*std::sin(sweep);r.nod=-.75f*pat;r.lift=-.71f*pat;
        point(.89f*std::sin(sweep),-.31f-.21f*pat,1.28f+.34f*std::cos(sweep),.18f*pat);break;
    }
    case 15:{
        float flick=beat(.23f,.34f,.43f),hold=beat(.39f,.63f,.85f);
        r.left=.98f*flick-.58f*hold;r.right=-.72f*flick+.96f*hold;r.lean=.91f*(hold-flick);
        r.lift=.77f*beat(.26f,.43f,.54f)-.63f*hold;r.pupil=.53f*flick-.81f*hold;r.nod=-.47f*hold;break;
    }
    case 16:{
        float curl=beat(.11f,.32f,.65f),release=beat(.47f,.58f,.76f);
        r.tuck=.78f*curl;r.left=-.75f*curl+.97f*release;r.right=-.8f*curl;
        r.lean=.62f*trace+.43f*release;r.wide=.21f*release;r.smile=.84f*beat(.61f,.74f,.89f);
        r.lift=-.66f*curl+.81f*release;break;
    }
    case 17:{
        float search=beat(.13f,.27f,.42f),indicate=beat(.27f,.54f,.78f),found=beat(.5f,.73f,.9f);
        if(zy){r.follow=.89f*beat(.27f,.4f,.6f);r.left=.84f*search;r.right=.93f*found;
            r.lean=.79f*(search-found);r.lift=.62f*found;r.wide=.32f*found;}
        else{r.follow=.68f*search;r.nod=.88f*indicate;r.smile=.65f*found;
            point(-.87f+.51f*trace-.42f*indicate,.53f+.71f*indicate,1.09f,.19f*indicate);}
        break;
    }
    case 18:{
        float floatLeaf=beat(.12f,.38f,.65f)*std::sin(8*pi*u),poke=beat(.61f,.74f,.87f);
        if(zy){r.follow=.62f*beat(.17f,.53f,.84f);r.right=-.68f*poke;r.left=.99f*poke;
            r.lean=.85f*side*poke;r.lift=.87f*poke;r.look=.64f*floatLeaf;}
        else{r.lean=.48f*floatLeaf;r.follow=.78f*poke;r.close=.69f*poke;
            point(.83f*floatLeaf+.14f,1.19f+.17f*std::cos(4*pi*u),1,.17f*poke);}
        break;
    }
    case 19:{
        float hold=beat(.09f,.41f,.79f),squint=beat(.38f,.55f,.72f);
        r.lift=.72f*hold;r.close=.72f*squint;r.nod=-.58f*squint;r.lean=.62f*squint;
        point(-1.17f+.21f*hold,.21f+1.01f*hold,.61f+.32f*squint,-.23f*squint);break;
    }
    case 20:{
        float a=beat(.1f,.28f,.47f),b=beat(.34f,.52f,.65f),press=beat(.61f,.7f,.82f);
        r.lean=.84f*(a-b);r.nod=-.65f*press;r.lift=-.8f*press;r.pupil=-.84f*(a+b+press);
        r.smile=.63f*beat(.73f,.82f,.95f);
        point(a-b,-.15f-.29f*press,1.19f+.28f*press,.17f*(a+b)-.14f*press);break;
    }
    case 21:{
        float probe=beat(.11f,.34f,.59f),pull=beat(.5f,.63f,.81f);
        r.left=-.97f*probe+.95f*pull;r.right=.46f*probe;r.lean=-.81f*probe+.58f*pull;
        r.lift=-.63f*probe+.88f*pull;r.pupil=-.96f*probe;r.nod=-.68f*probe;r.wide=.32f*pull;break;
    }
    case 22:{
        float a=beat(.16f,.27f,.43f),b=beat(.32f,.46f,.56f),c=beat(.58f,.68f,.81f);
        r.left=a-.81f*b;r.right=b+.88f*c;r.lean=.91f*(a-b)-.61f*c;r.close=.86f*(a+b);
        r.tuck=.51f*c;r.pupil=-.74f*c;r.lift=.72f*b-.5f*c;break;
    }
    case 23:{
        float pointUp=beat(.1f,.33f,.64f),reach=beat(.34f,.49f,.62f),empty=beat(.57f,.68f,.84f);
        if(zy){r.follow=.76f*pointUp;r.left=.97f*reach;r.right=.81f*reach;r.lift=.8f*reach-.74f*empty;
            r.pupil=-.95f*empty;r.wide=.27f*empty;}
        else{r.follow=.79f*empty;r.nod=.77f*pointUp-.49f*empty;
            point(side*(1.1f+.21f*reach),.34f+.92f*pointUp-.51f*empty,1.02f,.15f*reach);}
        break;
    }
    case 24:{
        float curl=beat(.09f,.39f,.81f),size=beat(.26f,.53f,.75f),laugh=beat(.59f,.78f,.9f);
        if(zy){r.tuck=.82f*curl;r.left=r.right=-.88f*curl;r.close=.88f*curl;r.lift=.77f*laugh;r.follow=.62f*laugh;}
        else{r.follow=.87f*size;r.smile=.87f*laugh;r.lean=side*.72f*size;r.lift=-.72f*laugh;
            point(side*(.35f+.94f*size),-.21f+.19f*size,1.26f,.22f*size);}
        break;
    }
    case 25:{
        float dash=ease((u-.29f)/.34f),tilt=beat(.14f,.39f,.64f);
        r.lift=.81f*tilt;r.wide=.3f*signal;r.lean=.74f*(1-2*dash);r.nod=-.65f*dash;
        point(1.07f-2.19f*dash,1.42f-.57f*dash-.99f*ease((u-.61f)/.15f),.92f,.19f*signal);break;
    }
    case 26:{
        float hide=beat(.08f,.48f,.86f),catchIt=beat(.58f,.71f,.84f);
        r.close=.74f*hide;r.look=.76f*catchIt;r.wide=.35f*catchIt;r.lift=-.51f*hide+.89f*catchIt;
        point(-1.32f+.05f*trace,-.21f+.76f*catchIt,1.04f-1.37f*hide,.14f*catchIt);break;
    }
    case 27:{
        float a=beat(.08f,.39f,.83f),b=beat(.24f,.38f,.51f),late=beat(.57f,.73f,.89f);
        r.left=a;r.right=.94f*b-.68f*late;r.lift=.78f*a-.38f*late;
        r.lean=-.64f*late;r.pupil=.26f*b;r.look=.67f*late;r.close=.5f*late;break;
    }
    case 28:{
        float trail=beat(.12f,.53f,.76f),recover=beat(.65f,.79f,.88f);
        r.pupil=-1.32f*trail;r.nod=-.82f*trail;r.left=.94f*trail;r.right=-.77f*trail;
        r.lean=-.82f*trail;r.lift=-.68f*trail+.77f*recover;r.smile=.75f*recover;break;
    }
    case 29:{
        float first=beat(.08f,.29f,.51f),second=beat(.28f,.49f,.69f),peek=beat(.58f,.74f,.91f);
        r.follow=.87f*peek;r.lift=zy?.89f*second:.6f*first;r.smile=.7f*peek;
        if(zy){r.left=-.86f*first;r.right=.88f*second;r.lean=.71f*(first-second);r.wide=.33f*second;}
        else{r.nod=.63f*first;point(-1.14f+.76f*first,.47f+1.02f*first,.97f,.16f*first);}
        break;
    }
    case 30:{
        float dash=beat(.14f,.22f,.35f),turn=beat(.18f,.36f,.51f),echo=ease((u-.43f)/.39f);
        if(zy){r.left=.96f*dash;r.right=.95f*turn;r.lean=.78f*(dash-turn);r.follow=.76f*beat(.46f,.65f,.87f);}
        else{r.follow=.73f*turn;r.lean=.65f*(1-2*echo);r.wide=.21f*dash;
            point(1.05f-2.11f*echo,1.34f-.45f*echo,1.05f,.13f*turn);}
        break;
    }
    case 31:{
        float a=beat(.11f,.24f,.37f),b=beat(.32f,.48f,.61f),c=beat(.56f,.69f,.85f);
        r.nod=.72f*(a+b+c);r.lean=.71f*(c-a);r.look=.83f*(c-a);r.wide=.18f*b;
        point(-1.15f*a+1.15f*c,1.08f+.4f*b,.94f,.17f*(a+b+c));break;
    }
    case 32:{
        float n=ease((u-.13f)/.65f),sway=std::sin(4*pi*n);
        r.lean=.63f*sway;r.lift=.75f*n;r.nod=.67f*n;r.smile=.86f*beat(.65f,.76f,.88f);
        point(1.12f*sway,1.06f+.27f*n+.13f*std::cos(4*pi*n),.8f,.2f*n);break;
    }
    case 33:{
        float a=ease((u-.13f)/.15f),b=ease((u-.33f)/.14f),c=ease((u-.57f)/.16f);
        r.lift=-.75f+.56f*(a+b+c);r.left=a-.95f*c;r.right=b-.93f*c;
        r.lean=.69f*(a-2*b+c);r.wide=.28f*c;r.nod=.83f*c;break;
    }
    case 34:{
        float tilt=beat(.11f,.41f,.73f),nod=beat(.61f,.76f,.88f);
        r.lean=-.97f*tilt+.52f*nod;r.left=-.77f*tilt;r.right=.97f*tilt;
        r.close=.76f*tilt;r.lift=.76f*nod;r.pupil=-.88f*nod;r.wide=.22f*nod;break;
    }
    case 35:{
        float draw=ease((u-.13f)/.39f),finish=beat(.39f,.64f,.81f);
        if(zy){r.left=.91f*finish;r.right=-.85f*finish;r.lift=.64f*finish;r.follow=.8f*beat(.1f,.29f,.5f);}
        else{r.lean=.67f*side*draw;r.follow=.78f*finish;r.smile=.7f*finish;
            point(side*(.28f+.95f*draw),-.38f+.29f*draw,1.24f-.21f*draw,.19f*finish);}
        break;
    }
    case 36:{
        float gaze=beat(.07f,.37f,.67f),tap=beat(.43f,.59f,.74f),nod=beat(.65f,.75f,.86f);
        if(zy){r.nod=.94f*gaze-.81f*nod;r.lift=.95f*gaze-.58f*nod;r.left=.77f*gaze;r.right=.89f*nod;r.follow=.67f*tap;}
        else{r.follow=.81f*gaze;r.lean=.72f*side*tap;
            point(side*1.19f,1.09f-1.39f*tap,1.03f,.19f*tap);}
        break;
    }
    case 37:{
        float hide=beat(.19f,.41f,.64f),look=beat(.54f,.66f,.83f);
        r.close=.94f*hide;r.lean=.69f*look;r.wide=.29f*look;r.lift=-.42f*hide+.52f*look;
        point(.99f-.71f*hide,1.17f-.11f*hide+.24f*look,1,.17f*signal);break;
    }
    case 38:{
        float answer=beat(.35f,.57f,.84f),rock=answer*std::sin(9*pi*u);
        r.look=.74f*trace;r.lift=.59f*signal;r.nod=.64f*rock;r.smile=.74f*answer;
        point(-1.16f+.17f*rock,.27f+.47f*rock,.88f+.26f*answer,.24f*signal);break;
    }
    case 39:{
        float flash=.32f+.65f*signal,blink=beat(.63f,.74f,.82f);
        r.lift=1.52f*flash-.73f;r.tuck=.68f*(1-flash);r.wide=.31f*flash;r.close=.93f*blink;
        r.left=flash;r.right=.81f*blink-.7f*flash;r.lean=.72f*trace;break;
    }
    case 40:{
        float cup=beat(.29f,.59f,.84f),wait=beat(.12f,.32f,.49f);
        r.left=.89f*wait-.68f*cup;r.right=-.94f*cup;r.lean=-.78f*wait;
        r.lift=-.77f*cup;r.pupil=-1.28f*cup;r.nod=-.63f*cup;r.wide=.28f*cup;break;
    }
    case 41:{
        float flash=beat(.09f,.22f,.29f)+beat(.31f,.41f,.5f),late=beat(.38f,.53f,.65f)+beat(.62f,.74f,.87f);
        if(zy){r.close=.94f*flash;r.left=.92f*flash;r.right=.82f*flash;r.follow=.72f*late;r.smile=.84f*late;}
        else{r.follow=.79f*flash;r.nod=.8f*late;r.lift=.45f*late;
            point(side*1.15f,.07f+.91f*late,1.08f,.17f*late);}
        break;
    }
    case 42:{
        float pass=beat(.14f,.47f,.81f),duck=beat(.27f,.52f,.76f);
        if(zy){r.tuck=.85f*duck;r.left=-duck;r.right=-.82f*duck;r.close=.91f*duck;r.lift=-.91f*duck;r.lean=-side*.82f*pass;}
        else{r.follow=.73f*duck;r.lift=.74f*pass;r.wide=.23f*pass;
            point(side*(2.17f*pass-.92f),1.11f+.29f*std::sin(pi*pass),.93f,.15f*pass);}
        break;
    }
    case 43:{
        float shade=beat(.14f,.51f,.87f),squint=beat(.25f,.56f,.73f);
        r.look=-.81f*shade;r.lean=-.84f*shade;r.close=.87f*squint;r.lift=.58f*squint;
        float eclipse=ease((shade-.77f)/.23f);
        point(-1.35f+1.16f*eclipse,.82f-.86f*shade,1.01f-2.57f*shade,.17f*squint);break;
    }
    case 44:{
        float low=ease((u-.16f)/.47f),dim=ease((u-.49f)/.24f);
        r.lift=-.74f*dim;r.nod=-.73f*low;r.look=.8f*low;r.close=.93f*dim;
        point(.76f+.5f*low,1.12f-1.58f*low,1.17f,-.25f*dim);break;
    }
    case 45:{
        float yawn=beat(.09f,.37f,.64f),slump=ease((u-.41f)/.24f);
        r.left=yawn-.83f*slump;r.right=.94f*yawn-.79f*slump;r.tuck=.69f*slump;
        r.lift=.94f*(yawn-slump);r.close=.95f*beat(.19f,.53f,.88f);r.nod=.78f*yawn;break;
    }
    case 46:{
        float dip=.58f*beat(.08f,.24f,.38f)+beat(.37f,.59f,.69f),wake=beat(.59f,.73f,.86f);
        r.left=-dip;r.right=.85f*dip-.74f*wake;r.lean=-dip+.52f*wake;r.lift=-.76f*dip+.96f*wake;
        r.close=.94f*dip;r.wide=.31f*wake;r.nod=.82f*wake;break;
    }
    case 47:{
        float rock=std::sin(6*pi*u)*beat(.06f,.38f,.84f),sleep=ease((u-.41f)/.3f);
        if(zy){r.left=.86f*rock;r.right=-.85f*rock;r.lean=.59f*rock;r.close=.97f*sleep;r.lift=-.73f*sleep;}
        else{r.follow=.71f*sleep;r.smile=.81f*sleep;
            point(side*(.42f+.79f*rock),1.04f+.26f*rock*rock,.93f,.12f*signal);}
        break;
    }
    case 48:{
        float light=beat(.12f,.37f,.63f),screen=beat(.17f,.52f,.86f);
        if(zy){r.close=.92f*light;r.left=.93f*light;r.right=-.84f*light;r.lean=-.86f*side*light;r.follow=.78f*beat(.45f,.65f,.87f);}
        else{r.lean=.75f*side*screen;r.follow=.67f*screen;r.lift=.76f*screen;
            point(1.26f*side,.58f+.82f*screen,.98f,.18f*screen);}
        break;
    }
    case 49:{
        float tap=beat(.36f,.48f,.59f),surprise=beat(.46f,.59f,.8f);
        if(zy){r.right=-.84f*tap;r.left=.91f*tap;r.lean=.76f*side*tap;r.follow=.78f*surprise;r.smile=.86f*surprise;}
        else{r.close=.88f*beat(.09f,.27f,.48f);r.lift=.96f*surprise;r.wide=.33f*surprise;r.lean=-.89f*side*surprise;
            point(-side*1.08f,-.34f+1.73f*surprise,1.08f,.2f*surprise);}
        break;
    }
    case 50:{
        float inhaled=beat(zy?.19f:.07f,zy?.46f:.39f,.74f),relax=beat(.43f,.7f,.91f);
        r.lift=.89f*inhaled-.87f*relax;r.close=.92f*relax;r.lean=.54f*side*relax;
        if(zy){r.left=.79f*inhaled-.7f*relax;r.right=.76f*inhaled-.72f*relax;r.tuck=.63f*relax;}
        else{point(side*1.07f,.26f+.64f*inhaled-.67f*relax,.95f,-.16f*relax);}
        break;
    }
    }
}
} // namespace prune::world::pane
