#include "expression_score.h"
#include "life.h"
#include <cmath>
#include <algorithm>
namespace prune::faces {
// Each line is an authored response. The green hand can point, curl in,
// reach up, retreat behind the plum, or cut across the line of sight.
const Score plum[count]={
    {"侧目量距离","oo=O-o",Listen,17,0,-12,4,8,14,2.35f},
    {"忽然想通","==hh^^",Tiptoe,0,-9,0,9,84,18,1.8f},
    {"瞄准一只眼","=o-Q-r",Ask,12,6,13,-4,18,-5,2.45f},
    {"追着影子找","iiO..O",DoubleTake,-14,3,-5,1,157,9,2.1f},
    {"歪着头犯疑","orhpdO",Pendulum,5,-4,22,0,23,4,2.7f},

    {"吓到缩成点","QQ..ii",PullBack,-10,-10,9,-10,107,18,1.85f},
    {"虚惊一场","OOxxuu",DrawIn,0,4,-5,-6,44,-6,2.3f},
    {"猛地抬眼","--QQrr",Stretch,1,-15,2,11,73,15,1.68f},
    {"被当场逮住","nnhi=o",Still,-14,1,7,6,231,-4,2.26f},
    {"不敢往下看","rruOuu",LookDown,8,15,-16,-3,162,3,2.5f},

    {"若无其事","QOrh-i",Twirl,-18,-7,0,3,205,8,2.45f},
    {"得意地挑眼","=oh^^^",Huff,9,-11,-11,5,11,15,2.35f},
    {"小事一桩","oommm-",Bow,-6,-4,9,6,140,16,2.15f},
    {"看我的","bb><nO",Call,13,-5,-7,8,40,18,1.93f},
    {"压住笑意","^^==^^",Flutter,0,1,0,-2,87,-4,2.4f},

    {"忍不住笑弯","bbffxx",Laugh,2,-6,8,-9,18,10,2.35f},
    {"收到惊喜","..QQnn",Nudge,11,-5,-7,10,139,15,1.98f},
    {"偷着乐","rr-nnn",Nestle,-9,4,16,-5,158,-6,2.6f},
    {"眨眼庆功","ih^Q^n",Nod,8,-3,-13,5,52,19,1.96f},
    {"笑到睁不开","nnvv^^",Rock,-2,-7,3,-12,61,11,2.7f},

    {"偷偷看回来","o=ou-u",Peek,-18,7,-12,-6,163,-7,2.65f},
    {"躲在绿球后","Oouuuu",DrawIn,11,7,12,-11,156,-6,2.44f},
    {"被夸得低头","hhgmuu",Bow,-7,8,8,-4,25,-7,2.7f},
    {"装作没听见","bo-ir=",Deny,-21,-5,2,2,210,-2,2.38f},
    {"越想越难为情","iiwcxx",Shiver,2,6,-11,-8,128,-5,2.23f},

    {"慢慢舒口气","rraa--",Drop,0,-5,0,-7,31,-3,3.1f},
    {"安静仰望","hhbbnn",Stretch,-5,-15,4,5,104,5,3.25f},
    {"听风闭眼","ossuun",Pendulum,14,-3,15,0,142,4,3.12f},
    {"懒洋洋斜倚","==r-uu",Nestle,-9,2,26,-8,154,-8,3.5f},
    {"晃着绿球出神","oojjos",Rock,1,5,-8,1,30,13,3.1f},

    {"困到点头","rrdd--",Nod,0,9,3,-11,204,-2,2.95f},
    {"硬撑着睁眼","uuO=dd",Flutter,3,2,-13,0,23,-8,2.75f},
    {"一只眼先睡","orou-u",Drop,-2,6,21,-8,161,-3,3.25f},
    {"迷糊惊醒","uu..OO",DoubleTake,9,-6,-8,4,66,19,1.95f},
    {"松软的哈欠","rrzzmm",Stretch,2,-14,6,9,101,11,3.25f},

    {"认真抗议","ookk==",Huff,14,4,-3,7,6,20,2.03f},
    {"嫌弃地躲开","ii=d-u",PullBack,-22,-9,15,-2,166,16,2.15f},
    {"你再说一遍","ss>Hrr",Listen,16,4,16,0,145,7,2.3f},
    {"扭过脸赌气","rr--><",Pout,-24,-5,-7,-7,197,15,2.63f},
    {"绝不答应","bbxxrr",Deny,1,5,0,-6,12,18,2.1f},

    {"失落垂眼","ooccww",Drop,0,12,2,-11,165,0,2.95f},
    {"忍住委屈","ww<>uu",Shiver,-6,7,-6,-6,136,-6,2.76f},
    {"被冷落了","hhpo--",Pout,-19,8,10,-6,236,2,2.67f},
    {"没接住的遗憾","QQssuu",LookDown,13,13,-13,-9,4,-2,2.5f},
    {"迟迟不肯放手","bbwuww",DrawIn,7,6,16,-8,151,-8,3.15f},

    {"我在听","sOojmm",Listen,16,-4,10,3,147,2,2.6f},
    {"让你先来","rrnnnu",Bow,12,6,0,-4,5,18,2.58f},
    {"靠过来吧","ooomnn",Nudge,16,-2,-14,-3,20,7,2.6f},
    {"守着你打盹","r=ruru",Peek,14,4,9,-5,224,1,3.1f},
    {"放心交给我","bbii^o",Nod,6,-7,-4,4,51,13,2.34f}
};
// The small octopus carries its expression into the hem. The tips are
// vertices on the original skirt, never separate hands or extra props.
const Score bean[count]={
    {"探头瞧个够","ooQhQQ",Tiptoe,13,1,-12,10,-4,9,1.91f},
    {"轮流竖起耳朵","sOHooh",DoubleTake,5,-5,10,3,8,2,2.18f},
    {"伏低了偷看","--.Qoo",Peek,11,7,-15,-16,4,-6,2.4f},
    {"怎么不动了","ooOp=o",Ask,5,6,24,-3,8,-3,2.25f},
    {"鼻尖追小虫","oo..ii",LookDown,-8,12,-4,-9,7,7,2.13f},

    {"整只吓僵","nnQQ..",Still,0,-9,0,15,9,9,1.74f},
    {"一缩再偷看","OOxxOu",DrawIn,-12,5,11,-18,8,4,2.16f},
    {"差点摔倒","iOQ.xx",PullBack,-13,-7,20,6,10,-8,1.82f},
    {"惊魂未定","..iiww",Shiver,5,-4,-4,6,-5,-5,2.32f},
    {"猛回头确认","oo-OQh",DoubleTake,19,-5,-15,8,-3,9,1.87f},

    {"看我多能干","bb^^^Q",Huff,-9,-12,13,11,10,2,2.24f},
    {"恶作剧得逞","==>on^",Twirl,13,3,-16,-4,4,9,2.35f},
    {"故意装乖","><OOss",Still,0,1,0,-6,-6,-6,2.04f},
    {"憋着坏主意","rr><-^",Squish,9,7,9,-12,8,8,2.28f},
    {"等着被夸","hhllHH",Call,4,-12,-7,12,9,10,2.4f},

    {"乐得拍地","OO^^vv",Laugh,0,-4,-6,-11,9,8,2.36f},
    {"笑到一边倒","nnxf^-",Rock,-7,-2,25,-13,9,-4,2.43f},
    {"兴奋得发抖","..HH^^",Shiver,7,-8,0,9,8,10,1.83f},
    {"和你击掌","boQ^nn",Nudge,13,-1,-16,6,-6,10,1.89f},
    {"笑眯眯点两下","ooggnn",Nod,0,4,6,-6,6,6,2.16f},

    {"藏半张脸","hhuxuO",DrawIn,-14,6,18,-13,9,-4,2.53f},
    {"偷看被发现","-o.o--",PullBack,18,1,-16,-6,4,9,2.05f},
    {"缩成小团子","oocaau",Squish,1,8,1,-19,10,10,2.7f},
    {"怯生生招呼","pponun",Call,8,3,-12,-9,-4,8,2.33f},
    {"顾左右装忙","o=o-=o",Deny,2,2,8,-3,8,1,2.12f},

    {"摊成小饼","bbtt--",Squish,0,-4,0,-21,-6,-6,3.04f},
    {"晒得暖洋洋","hh^^uu",Stretch,-4,-17,-8,6,5,5,3.3f},
    {"晃晃听歌","o-nnun",Pendulum,1,-3,-6,-8,9,1,3.14f},
    {"贴地发呆","oo..ss",Drop,1,8,0,-14,-8,-8,3.13f},
    {"蹭在一边歇会","orsu-m",Nestle,9,3,-22,-11,-5,7,3.23f},

    {"睡眼轮班","ouuouu",Flutter,4,5,8,-8,3,4,3.07f},
    {"哈欠没打完","rrvvQO",Stretch,2,-15,1,12,9,9,2.94f},
    {"困得黏住地面","ssdd--",Drop,3,9,-5,-17,-7,-7,3.3f},
    {"睡梦里偷笑","uunnu^",Rock,-6,-4,-11,-9,2,6,3.18f},
    {"脑袋往下栽","==uu.i",Nod,2,11,17,-12,7,-5,2.76f},

    {"不服气拍两下","bbkkxx",Huff,7,5,-2,-8,9,9,2.14f},
    {"才不要","ooxz--",Deny,3,2,2,-13,10,8,2.31f},
    {"只生一半气","rr>Q>n",Ask,-10,4,17,-6,9,-4,2.51f},
    {"用力忍耐","==vvrr",Shiver,0,6,-6,-9,-8,-8,2.33f},
    {"抱紧自己不理你","oorr-u",Pout,-20,6,9,-14,4,7,2.72f},

    {"想被抱一抱","wwyyHH",Call,4,-11,3,4,10,10,2.66f},
    {"委屈得快化掉","oocwdd",Drop,0,8,-4,-19,4,6,2.75f},
    {"小声认错","..ppuu",Bow,3,12,2,-13,3,2,2.51f},
    {"怕你不理我","ooOwuw",Peek,12,3,-14,-8,-6,7,2.72f},
    {"努力忍住眼泪","<>xxww",Flutter,-5,-10,1,-6,8,8,2.67f},

    {"黏过来蹭蹭","oomnuu",Nestle,10,1,-21,-10,-4,8,2.67f},
    {"听你慢慢讲","bboHmm",Listen,17,1,14,2,7,-3,2.53f},
    {"学你眨一边","Oo^o-n",Twirl,10,-3,11,4,9,4,2.04f},
    {"赶紧来安慰","QQuonn",Nudge,16,3,-9,-4,4,10,2.27f},
    {"想一起睡","ssunuu",Rock,7,5,-13,-13,-3,4,3.12f}
};

const Score& score(bool little,int id){return (little?bean:plum)[std::clamp(id,0,count-1)];}

namespace {
float ease(float t){
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}
Lid shape(char s,int side){
    switch(s){
    case 'Q':return {1.36f,1.65f,0,0,.035f};
    case 'O':return {1.07f,1.48f,0,0,.018f};
    case 'H':return {1.28f,1.32f,-.23f,0,.06f,-.47f};
    case 'h':return {1.13f,1.08f,0,0,.092f,.36f};
    case 'b':return {.83f,1.29f,-.19f,0,.031f,-.51f};
    case '.':return {.46f,.76f,0,0,.013f};
    case 'i':return {1.17f,.75f};
    case '-':return {.24f,1.49f};
    case 'u':return {.24f,1.56f,.93f,0,-.021f};
    case 'n':return {.25f,1.48f,-.74f,0,.026f};
    case '^':return {.265f,1.58f,-1.14f,0,.061f};
    case 'v':return {.24f,1.48f,-.28f,0,.036f,0,-1.5f};
    case 'f':return {.30f,1.64f,-.93f,0,.017f,-.24f,-.48f};
    case 'a':return {.36f,1.57f,.93f,-.41f*side,.012f,.08f};
    case 'c':return {.83f,1.35f,.32f,-.29f*side,-.075f,.39f};
    case 'l':return {.43f,1.61f,-.23f,.43f*side,.038f,-.61f};
    case 't':return {.24f,1.62f,-.10f,0,.069f,.04f};
    case 'z':return {.285f,1.37f,.08f,0,-.04f,.19f,-1.79f};
    case 'j':return {1.06f,.92f,.04f,.48f*side,.025f};
    case 'g':return {.52f,1.39f,-.62f,-.44f*side,.041f,.46f};
    case 'k':return {.48f,1.50f,.41f,.77f*side,.022f,.18f};
    case 'y':return {.86f,1.40f,.18f,-.62f*side,.04f,.19f};
    case 'x':return {.245f,1.48f,.19f,-.37f*side,.014f,0,1.55f};
    case 's':return {.62f,1.04f};
    case 'd':return {.35f,1.33f,.18f,0,-.087f,.57f};
    case 'p':return {.78f,1.09f,0,0,-.091f};
    case 'm':return {.30f,1.43f,-.29f,0,.021f};
    case '=':return {.39f,1.32f,0,0,0,.49f};
    case 'r':return {.72f,1.23f,0,0,-.022f,.63f};
    case 'w':return {.60f,1.19f,.13f,-.55f*side,-.047f,.56f};
    case '>':return {.42f,1.46f,.13f,-.85f,0,.36f};
    case '<':return {.42f,1.46f,.13f,.85f,0,.36f};
    default:return {};
    }
}
Lid mix(Lid a,Lid b,float w){
    auto L=[&](float x,float y){return x+(y-x)*w;};
    return {L(a.h,b.h),L(a.w,b.w),L(a.bow,b.bow),L(a.slant,b.slant),
            L(a.rise,b.rise),L(a.lid,b.lid),L(a.pinch,b.pinch)};
}
}
FaceRig Take::apply(bool little,Pose& p,OrbPoint& orb)const{
    FaceRig rig;
    if(!active())return rig;
    const Score& s=score(little,id);
    const float u=age/s.seconds,dir=float(side);
    if(u<=0||u>=1)return rig;
    const bool sudden=id/5==Alarm;
    auto beat=[u](float t,float width){return ease(1-std::abs(u-t)/width);};
    const float timeIn=sudden?.074f:.145f;
    float w=fade*ease(u/timeIn)*ease((1-u)/.17f);
    float follow=fade*ease((u-.026f)/(timeIn+.047f))*ease((1-u)/.139f);
    float a=beat(.29f,.16f),b=beat(.57f,.17f),c=beat(.75f,.105f);
    float rock=std::sin((u-.08f)*7.6f),quick=std::sin(u*16.8f);
    float j=0,turn=0,lean=0,dip=0,lift=0,reach=0,blink=0,press=0,clutch=0;
    float nod=a+b*.68f;
    switch(s.move){
    case Tiptoe: lift=.09f*a;lean=.16f*b;j=.13f*b;reach=.42f*a;break;
    case Listen: lean=.13f*rock;turn=.13f*b;reach=.46f*(b-a);j=.28f*rock;break;
    case PullBack: lean=.17f*a;turn=-.19f*a;dip=.088f*a;lift=.07f*b;reach=-.8f*a;break;
    case Ask: lean=.19f*(a-b);j=.72f*(b-a);turn=.21f*c;press=b;break;
    case Pendulum: lean=.27f*rock;j=.9f*rock;turn=.29f*rock;reach=rock;break;
    case DoubleTake: turn=.38f*(b-1.3f*a);j=b-a;blink=beat(.441f,.048f);lift=.083f*(b-a);break;
    case Flutter: blink=beat(.24f,.045f)+beat(.38f,.051f)+beat(.78f,.06f);lean=.08f*quick;break;
    case Nestle: lean=-.18f*b;dip=.07f*nod;press=b;clutch=.16f;reach=.36f*b;break;
    case DrawIn: clutch=.38f*a+.32f*b;dip=.11f*a;reach=-.81f*a;press=b;break;
    case Stretch: lift=.1f*b-.08f*a;dip=-.19f*b;reach=.46f*b;break;
    case Bow: dip=.25f*b+.06f*c;lift=-.077f*b;press=b;reach=-.39f*b;break;
    case Nudge: turn=.13f*a;lean=-.16f*nod;lift=.08f*(b-a);reach=nod;break;
    case Nod: dip=.24f*nod;lift=-.052f*nod;reach=.41f*nod;break;
    case Drop: dip=.12f*b;lift=.07f*a-.068f*b;clutch=.26f*b;reach=-.66f*b;break;
    case LookDown: dip=.17f*nod;turn=.27f*(b-a);j=.94f*(b-a);reach=-.42f*a;break;
    case Peek: turn=.56f*b;lean=-.24f*b;clutch=.25f*(1-b);j=.84f*b;break;
    case Shiver: lean=.08f*std::sin(39*u);lift=.036f*std::cos(39*u);reach=quick*.41f;break;
    case Laugh: lift=.065f*quick;dip=.09f*quick;lean=.10f*rock;reach=.87f*quick;break;
    case Deny: turn=.443f*quick;j=.64f*quick;dip=.049f*b;reach=-quick;break;
    case Huff: dip=-.12f*a;lift=.09f*a-.083f*b;reach=a-b;press=b;break;
    case Squish: lift=.13f*a-.035f*b;clutch=.28f*(1-a);press=b;reach=-.54f*b;break;
    case Twirl: turn=.28f*(a-c);lean=-.18f*rock;j=-rock;reach=rock;break;
    case Pout: turn=-.27f*b;dip=-.13f*b;press=.74f;clutch=.21f*b;reach=-b;break;
    case Rock: lean=.219f*rock;dip=.114f*b;lift=.049f*quick;reach=.56f*rock;break;
    case Call: lift=.081f*nod;reach=quick;turn=.14f*rock;dip=-.11f*nod;break;
    case Still: lift=-.04f*c;break;
    }
    rig.weight=w;
    rig.spacing=(id/5==Alarm?.023f:id/5==Hurt?-.006f:.003f);
    for(int e:{0,1}){
        int k=side==1?e:1-e;
        float v=u-(k&&s.eyes[2]!=s.eyes[3]?.035f:0);
        Lid l=mix(shape(s.eyes[k],2*k-1),shape(s.eyes[2+k],2*k-1),
                    ease((v-(sudden?.13f:.198f))/(sudden?.1f:.152f)));
        l=mix(l,shape(s.eyes[4+k],2*k-1),ease((v-.594f)/.148f));
        l.slant*=dir;
        rig.eye[e]=mix(l,shape('-',1),blink);
    }
    const float yaw=s.yaw*.0174533f,roll=s.bank*.0174533f,tilt=s.tilt*.0174533f;
    p.gazeX+=(std::clamp(dir*(yaw*2.16f+j),-1.f,1.f)-p.gazeX)*w;
    p.gazeY+=(std::clamp(-tilt*4-dip*2,-1.f,1.f)-p.gazeY)*w;
    // The planted skirt supports a wider yaw than pitch or bank.
    const float tip=little?.235f*std::tanh((-tilt-dip)/.245f):-tilt-dip;
    const float bank=little?.315f*std::tanh((roll+lean)/.345f):roll+lean;
    p.pitch+=follow*(tip-p.pitch*.84f);
    p.roll+=follow*(dir*bank-p.roll*.86f);
    p.yaw+=follow*(dir*(little?.51f*std::tanh((yaw+turn)/.55f):yaw+turn)-p.yaw*.87f);
    p.stretch+=follow*std::clamp(.01f*s.stretch+lift,-.22f,.21f);
    p.bend+=follow*dir*(.03f*s.yaw/12.f-.068f*lean+.038f*turn);
    if(little){
        float left=.10f*s.arm,right=.10f*s.accent;
        switch(s.move){
        case Laugh:case Huff: left*=quick;right*=-quick;break;
        case Listen:case Pendulum:case Deny:left+=.68f*rock;right-=.68f*rock;break;
        case Call:case Twirl: right*=quick;break;
        case Bow:case Shiver:case Nudge:left-=.61f*reach;right+=.48f*reach;break;
        default:left-=.32f*press;right-=.44f*press;break;
        }
        float foot=1-.46f*std::min(1.f,std::abs(bank*2.1f)+std::abs(tip*1.9f));
        left*=foot;right*=foot;
        p.tapLeft+=follow*std::clamp(side==1?left:right,-1.f,1.f);
        p.tapRight+=follow*std::clamp(side==1?right:left,-1.f,1.f);
        p.tuck+=follow*clutch;
        p.lag+=follow*(1.77f*lift+.17f*reach-.18f*press);
    }else{
        // Blend angular displacement rather than cartesian endpoints.
        // Never take a chord through the head or reverse at the pi seam.
        constexpr float pi=3.141592654f;
        float target=side==1?s.arm*pi/180:pi-s.arm*pi/180;
        float halfway=.405f*s.seconds;
        float angular=halfway+std::remainder(target-orbit-halfway,2*pi);
        float reachW=fade*ease((u-.022f)/.344f)*ease((1-u)/.346f);
        float radial=1+reachW*(s.accent*.01f+.064f*reach);
        float phase=std::atan2((orb.z-orb.x*orbZ/orbX)/1.26f,orb.x/orbX);
        float travel=age*.82f+std::remainder(phase-orbit-age*.82f,2*pi);
        auto shifted=Orbit::at(phase+reachW*(angular-travel+dir*.38f*reach));
        const auto natural=Orbit::at(phase);
        // Release a pending mouse lean back to the actual orbit with no
        // discontinuity in the first or last frame.
        orb={shifted.x*radial+(orb.x-natural.x)*(1-reachW),
             shifted.y*radial+(orb.y-natural.y)*(1-reachW),
             shifted.z*radial+(orb.z-natural.z)*(1-reachW)};
        p.orbPulse+=follow*(.095f*reach+.068f*press);
    }
    return rig;
}

// Select only in a genuine gap. The two decks are deliberately not part of
// Life's RNG, so changing a blink cannot change a planned route or a save.
bool Actor::facing(const Pose& self,const Pose& peer,int side){
    auto looking=[](const Pose& p,int d){
        return p.eyeOpen>.23f&&std::cos(p.yaw)>.12f&&
            d*(std::sin(p.yaw)+.28f*p.gazeX)>-.16f;
    };
    return looking(self,side)&&looking(peer,-side);
}
void Actor::invite(Pose& pose,OrbPoint& orb)const{
    if(signal<=0)return;
    float t=1.18f-signal;
    auto ease=[](float u){u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
    float w=ease(t/.36f)*ease(signal/.49f);
    pose.yaw+=signalSide*.29f*w;
    pose.gazeX+=(signalSide*.85f-pose.gazeX)*w;
    float arc=4*w*(1-w)*std::clamp(std::abs(orb.x-signalSide)-.34f,0.f,1.f);
    orb.x+=(1.19f*signalSide-orb.x)*w;
    orb.y=std::min(1.31f,orb.y+(.38f+.24f*std::sin(t*11)-orb.y)*w+.94f*arc);
    orb.z+=(.61f-orb.z)*w;
    float smile=ease((t-.65f)/.22f)*ease(signal/.31f);
    pose.curl-=.78f*smile;pose.eyeOpen*=1-.49f*smile;
}
void Actor::tick(float dt,bool little,const life::Life& life,bool allowed,int side,bool together,
                 bool sleepy,float phase,int hour,const Actor* other,bool seen){
    if(!rng){
        rng=life.seed^(little?0x734bce31u:0xa2bf3d91u);
        rng^=rng>>16;rng*=0x7feb352du;rng^=rng>>15;
        wait=little?.58f:.98f;
    }
    auto rand01=[&](){rng=rng*1664525u+1013904223u;return (rng>>8)*(1.f/16777216.f);};
    const auto& m=life.m[little];
    const bool newEvent=!m.memory.empty()&&m.memory.back().at>memory;
    if(newEvent){
        const auto& e=m.memory.back();
        memory=e.at;
        if(std::abs(e.change)>.06f)wait=std::min(wait,.36f);
    }
    reply=std::max(0.f,reply-dt);
    retry=std::max(0.f,retry-dt);
    signal=std::max(0.f,signal-dt*(allowed&&together&&!sleepy?1:5));
    if(take.active()){
        take.age+=dt;
        if(!allowed||take.fade<1)take.fade-=dt*7.5f;
        if(take.age>=score(little,take.id).seconds||take.fade<=0){
            take={};wait=(little?2.2f:3.5f)+rand01()*4;
        }
        return;
    }
    wait-=dt;
    if(!allowed)return;
    bool cue=together&&!sleepy&&other&&other->take.active()&&other->take.fade>.92f&&
        other->take.age>.56f&&other->take.age<.92f&&reply<=0&&other->reply<=0;
    if(!little&&cue&&!seen&&retry<=0){
        signal=1.18f;signalSide=side;retry=8;
    }
    bool answering=cue&&seen;
    if(!little&&signal>0&&seen&&together&&!sleepy&&other&&other->take.active()&&
       other->take.fade>.92f&&other->reply<=0&&reply<=0&&signal<.91f)
        answering=true;
    if(signal>0&&!answering)return;
    if(wait>0&&!answering)return;
    const auto& n=m.needs;
    float mood=n[life::Mood],energy=n[life::Energy],quiet=n[life::Quiet],play=n[life::Play];
    float friction=life.bond[life::Friction];
    float weights[Families]={
        .4f+2*n[life::Curiosity],.04f+.8f*m.flinch,
        .12f+play*mood,mood*play*(little?3.3f:1.7f),
        together?(little?.53f:.84f):.07f,.25f+1.4f*quiet,
        .06f+(1-energy)*(1-energy)*3+(hour>=23||hour<6?.85f:0),
        friction*2+.03f,.025f+std::max(.0f,.43f-mood)*3,
        together?1.3f*life.bond[life::Closeness]+n[life::Social]:.04f};
    if(family>=0)weights[family]*=.23f;
    if(sleepy&&together){weights[Tender]+=4;weights[Ease]+=2;weights[Delight]=0;}
    for(auto it=m.memory.rbegin();it!=m.memory.rend()&&life.now-it->at<12;++it){
        const auto& ev=it->what;
        const float boost=float(10*std::exp(-(life.now-it->at)/6));
        int match=ev=="吓一跳"||ev=="弄丢绿球"?Alarm:ev=="被捉弄"||ev=="被拎起"?Protest:
            ev=="邀请被拒"?Hurt:ev=="被轻触"?(little?Delight:Bashful):
            ev=="收到安慰"||ev=="收到道歉"?Tender:ev=="专注完成"||ev=="找到绿球"?Pride:
            ev=="惹恼同伴"?Bashful:ev=="睡醒"?Drowsy:ev=="发现指针"?Investigate:-1;
        if(match>=0){weights[match]+=boost;break;}
    }
    if(answering){
        int source=other->family;
        weights[source==Hurt||source==Alarm?Tender:source==Protest?Bashful:
                source==Drowsy?Ease:source==Pride?Delight:little?Investigate:Tender]+=8;
        reply=other->take.age+7;
    }
    float sum=0;
    for(float x:weights)sum+=x;
    float r=rand01()*sum;
    family=0;
    while(family<Families-1&&(r-=weights[family])>0)++family;
    const int start=family*5;
    std::uint64_t mask=31ull<<start;
    if((used&mask)==mask)used&=~mask;
    int pool[5]{},k=0;
    for(int j=start;j<start+5;++j)if(!(used&(1ull<<j)))pool[k++]=j;
    int id=pool[int(k*rand01())];
    used|=1ull<<id;
    take={id,together?side:(rand01()<.5f?-1:1),0,1,phase};
    ++draws;
}
}
