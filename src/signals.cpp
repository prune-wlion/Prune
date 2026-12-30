#include "animation_detail.h"
#include "signals.h"
#include <algorithm>
#include <cmath>

namespace prune::signals {
namespace {
// Times in seconds, before the actor's tempo adjustment. A single signal can
// be performed by either animal and faces the participant or point of interest.
constexpr Info repertoire[]={
    {"环顾","确认两边都有活动空间",3.60f},
    {"侧耳","分辨刚才的声响来自哪边",2.75f},
    {"伏低找寻","沿地面寻找刚刚掉落的东西",3.50f},
    {"追云","跟随从高处飘过的影子",4.40f},
    {"嗅一嗅","小心辨认陌生气味",2.55f},
    {"晨间伸展","伸展蜷了一夜的身体",3.80f},
    {"松松肩","放松左右两侧的紧张感",3.25f},
    {"闭目养神","短暂让眼睛离开亮光",4.80f},
    {"走神","沉浸在自己的小世界里",4.60f},
    {"呵欠","承认自己有些困倦",3.15f},
    {"抖落","甩掉身上的小水珠",2.25f},
    {"梳洗","抚平脸旁的一小块皱褶",3.70f},
    {"找平衡","在一侧支撑不稳时稳住重心",3.20f},
    {"数节拍","听清节拍再轻轻跟上",3.35f},
    {"蹑伏","贴地等待感兴趣的目标靠近",3.40f},
    {"找个舒服姿势","试试两边再选一侧靠下",4.25f},
    {"守着同伴","抬眼留意四周同时照看身边的朋友",4.65f},
    {"找朋友","先看原来的位置再望向远处",3.00f},
    {"独处","朝外侧转身安静呼吸",5.20f},
    {"睡醒舒展","揉开睡眼逐渐抬起身体",3.90f},

    {"招呼来玩","向同伴发出邀请并等它看过来",2.40f},
    {"答应","清楚点头并朝对方靠拢",1.90f},
    {"婉拒","轻轻摇头告诉对方暂时不玩",2.35f},
    {"拿不定主意","想靠过去又收回身子",2.85f},
    {"耐心等候","给对方留一点考虑时间",3.60f},
    {"请求帮忙","指出困难所在再看向朋友",2.50f},
    {"愿意分享","展示自己的发现并让出一半空间",2.70f},
    {"低头致歉","收起玩心向受伤的同伴道歉",3.05f},
    {"轻声安慰","低到伙伴的视线高度温柔回应",3.30f},
    {"认真道谢","向帮过自己的朋友鞠躬致谢",2.45f},
    {"挥别","临走前回头挥一下",2.75f},
    {"久别重逢","认出伙伴并打个招呼",2.20f},
    {"收到","停下手头的事确认听见",1.55f},
    {"喝彩","为同伴刚完成的动作鼓掌",2.55f},
    {"逗一下","突然探出再装作若无其事",2.60f},
    {"原谅","放下戒心重新看向朋友",2.80f},
    {"轻点声","示意边上有人在休息",2.25f},
    {"到这边来","连招两下给伙伴指路",2.70f},
    {"能轮到我吗","提醒伙伴自己也想试一试",2.45f},
    {"让给你","结束自己的回合并示意对方上场",2.25f},
    {"加把劲","在伙伴犹豫时给出肯定",2.30f},
    {"当心","赶在对方碰上前示警",1.85f},
    {"还好吗","探身确认对方的感受",2.65f},
    {"和好","靠近朋友并放松地蹭一蹭",3.40f},
    {"安静陪着","朝着对方坐好留在原地",4.60f},

    {"委屈","安静承受刚才受到的冒犯",2.90f},
    {"小得意","把刚才的小成就展示给对方",2.60f},
    {"失落","放下刚刚落空的期待",2.95f},
    {"一惊","躲开突然出现的动静再确认安全",1.95f},
    {"不好意思","藏起目光又悄悄看回来",2.65f},
    {"松了口气","确认安全后缓慢卸力",3.10f},
    {"留个心眼","提防下一次突然的捉弄",2.75f},
    {"藏不住的开心","用小幅颤动回应好消息",2.65f},
    {"闹别扭","背过一点身等对方察觉",3.10f},
    {"心虚","偷看自己的恶作剧是否闯祸",2.80f},
    {"被吸引","对新鲜东西多看两眼",2.50f},
    {"没看明白","换两个角度重新理解",3.10f},
    {"下定决心","收拢注意力准备再试",2.10f},
    {"心满意足","回味伙伴的善意",3.65f},
    {"想念","望向同伴原本在的位置",3.85f},

    {"趋近","把重心移到将要出发的一侧",1.70f},
    {"退回","收回探出的身体并稍稍后撤",1.65f},
    {"撑稳","稳住底部以承受即将到来的碰触",1.55f},
    {"探路","先瞄一眼前方再决定行动",2.00f},
    {"安顿","散去上一段动作留下的惯性",1.95f},
    {"侧身避让","倾身给来物留下通道",1.75f},
    {"瞄准","确认目标的高度和方向",2.00f},
    {"预备","把身体压低蓄一点力",1.70f},
    {"条件反射","短促缩身保护自己",1.35f},
    {"跟上","顺着伙伴前进的方向调整步调",2.05f},
    {"重新站稳","从意外的倾斜中恢复平衡",2.15f},
    {"留点空间","退开一点让伙伴安心",2.35f},
    {"回望","离开前最后确认同伴的位置",2.15f},
    {"放轻动作","收住动作以免打扰睡着的伙伴",2.50f},
    {"喘口气","用两次深呼吸恢复节奏",3.05f},

    {"展示绿球","将目光引到轨道上的小球",2.45f},
    {"想借绿球","从绿球望向同伴征求许可",2.65f},
    {"借出绿球","把球送向准备接球的朋友",2.35f},
    {"接住绿球","仰头迎接并吸收落球的力量",2.10f},
    {"追球","追踪滚动中的绿点",2.90f},
    {"藏球","护住绿球再偷偷确认对方的反应",2.95f},
    {"脱手","发现球从身旁溜走了",2.15f},
    {"找绿球","来回搜寻附近的地面和角落",3.65f},
    {"找到了","锁定丢失的小球并招呼伙伴",2.30f},
    {"把球还回去","小心向同伴推送绿球",2.50f},
    {"绿球引路","用小球标明接下来的方向",3.10f},
    {"借球安慰","把绿球轻轻送到伙伴眼前",3.35f},
    {"把球顶回去","压低重心反弹来球",2.00f},
    {"护球","挡住从侧面靠近的身影",2.40f},
    {"回到轨道","接引绿球重新开始环绕",2.95f},

    {"拿出来","从身侧取出准备使用的物品",2.35f},
    {"细细端详","凑近检查物件表面的细节",3.15f},
    {"拨动","轻推物件并追踪转动的方向",2.90f},
    {"敲两下","试探材质和回弹",2.35f},
    {"阅读","逐行辨认眼前的内容",4.10f},
    {"递给你","把手中的物件送至交接处",2.60f},
    {"收下","稳稳接过并查看礼物",2.65f},
    {"一起看","在物件与伙伴之间交换目光",3.50f},
    {"整理修好","把歪掉的小物扶正再检查",3.15f},
    {"收起来","确认用完再把物件妥善收好",2.65f}
};
static_assert(sizeof(repertoire)/sizeof(*repertoire)==Count);

float ease(float x){
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

// Work in percentages along a single right-facing action, then mirror once.
// Cues overlap. Look leads a shift in weight, the soft skirt follows it.
struct Score {
    bool zy;
    float t;
    Pose p{};
    float rise(float a,float b) const {return ease((t-a)/(b-a));}
    float operator()(float a,float b,float c,float d) const {return rise(a,b)*(1-rise(c,d));}
    float operator()(float a,float b,float c) const {return (*this)(a,b,b,c);}
    void glance(float x,float y=0) { p.gazeX+=x; p.gazeY+=y; }
    void turn(float x,float y=0) { p.yaw+=(zy?.52f:.63f)*x; p.pitch+=(zy?.16f:.25f)*y; }
    void look(float x,float y=0) { glance(x,y);turn(x,y); }
    void tilt(float x) {
        p.roll-=(zy?.132f:.246f)*x;
        p.bend+=(zy?.054f:.027f)*x;
        p.sway+=.021f*x;
    }
    void riseBody(float x) {
        p.stretch+=(zy?.110f:.097f)*x;
        if(zy)p.lag-=.43f*x;
        else p.orbPulse+=.059f*x;
    }
    void nod(float k) {
        p.pitch-=(zy?.159f:.269f)*k;
        p.gazeY-=.65f*k;
        riseBody(-.66f*k);
    }
    void bright(float k) { p.eyeOpen+=.31f*k; p.eyeWide+=.16f*k; }
    void narrow(float k) { p.eyeOpen-=.57f*k; }
    void close(float k,float curl=.93f) {
        p.eyeOpen-=.82f*k;
        p.eyeWide+=.16f*k;
        p.curl+=curl*k;
    }
    void smile(float k) {close(k,-1);}
    // Lift the native hem on zy. Prune uses the facing cheek and the orbit.
    void offer(float k) {
        if(zy) {p.rub+=.94f*k;p.dab+=.37f*k;}
        else {p.bend+=.036f*k;p.roll-=.104f*k;p.orbRadius+=.094f*k;}
    }
    void tap(float near,float far=0) {
        if(zy) {p.tapRight+=near;p.tapLeft+=far;}
        else {p.roll+=.153f*(near-far);p.orbAngle+=.44f*(near-far);p.orbPulse+=.075f*(near+far);}
    }
    void tuck(float k) {
        if(zy)p.tuck+=.096f*k;
        else p.orbRadius-=.11f*k;
        riseBody(-.63f*k);
    }
    void pulse(float phase,float radius,float size=0) {
        if(zy)return;
        p.orbAngle+=phase;p.orbRadius+=radius;p.orbPulse+=size;
    }
};


void routine(int id,Score& q) {
    auto& p=q.p;
    switch(id) {
    case Survey: {
        float east=q(7,21,30,48),west=q(31,51,66,83),check=q(67,82,97);
        q.glance(q(1,10,27,42)-q(29,42,63,76)+.55f*check);
        q.turn(east-.93f*west+.42f*check,.28f*west);
        q.riseBody(.51f*q(8,29,56,82));
        q.close(q(72,76,81),.22f);
        break;
    }
    case Listen: {
        float first=q(2,13,24,40),tip=q(20,37,66,94),nod=q(57,68,81);
        q.glance(.9f*first+.46f*tip,.58f*first);
        q.turn(.6f*tip);q.tilt(-tip+.3f*nod);
        q.bright(first);q.narrow(.48f*tip);q.nod(.48f*nod);
        q.tap(.49f*q(30,48,65,85));
        break;
    }
    case InspectGround: {
        float low=q(6,27,68,94),trail=q(14,39,47,55)-.52f*q(48,62,70,82);
        q.glance(.88f*trail,-q(1,17,65,89));q.turn(trail,-1.2f*low);
        q.riseBody(-low);q.tilt(.47f*trail);q.narrow(.70f*q(39,46,64,77));
        q.offer(.71f*q(48,58,67,81));break;
    }
    case SkyWatch: {
        float up=q(6,26,66,87),path=q(4,19,27,64)-q(27,64,74,94);
        q.look(-path,up);q.tilt(.49f*path);
        q.glance(1.15f*q(33,44,53));q.riseBody(.79f*up);q.bright(.83f*q(33,47,79));
        q.close(q(78,81,85),.14f);break;
    }
    case Sniff: {
        float nose=q(9,26,74,96),in=q(23,31,43)+.78f*q(43,51,61),out=q(56,69,84);
        q.look(.63f*nose,-.5f*nose+.57f*in);q.tilt(nose-.71f*out);
        q.narrow(.45f*nose);q.close(.67f*in);q.bright(.80f*out);
        q.riseBody(.57f*in-.42f*out);if(q.zy)p.mouth=.29f*in;
        break;
    }
    case MorningStretch: {
        float low=q(3,18,35),up=q(17,40,57,72),sigh=q(57,74,94);
        q.close(q(11,26,70,90));q.riseBody(1.12f*up-low-.61f*sigh);
        q.look(0,up-.71f*low-.35f*sigh);q.tilt(.55f*q(27,44,61)-.46f*q(44,60,82));
        q.tap(.9f*q(14,36,53,70),.95f*q(26,50,61,79));q.pulse(.17f*up,.07f*up);
        break;
    }
    case Unwind: {
        float twist=q(5,20,27,48)-q(29,52,64,83),relax=q(60,78,94);
        q.turn(twist);q.glance(-.75f*twist);q.tilt(.85f*twist);
        q.riseBody(.47f*q(8,33,58,79)-.7f*relax);q.close(.95f*relax);
        q.tap(.66f*q(17,30,46),.72f*q(42,61,75));break;
    }
    case RestEyes: {
        float rest=q(15,26,73,88),breathe=q(20,41,55)-.85f*q(44,65,82);
        q.close(rest+q(4,8,14),.84f);q.riseBody(-.5f*rest+.33f*breathe);
        q.turn(0,.42f*breathe);q.tilt(-.27f*rest);q.pulse(-.42f*rest,-.08f*rest);
        break;
    }
    case Daydream: {
        float far=q(4,24,60,78),drift=q(20,52,65,77),returning=q(65,76,89);
        q.look(.52f*far,.93f*far-.47f*returning);
        q.tilt(-.68f*drift);q.narrow(.7f*drift);q.bright(.71f*returning);
        q.riseBody(.37f*far-.59f*drift+.67f*returning);
        q.close(q(78,82,88),.16f);q.pulse(-.53f*drift,0);
        break;
    }
    case Yawn: {
        float open=q(15,39,51,67),down=q(55,74,91),squint=q(2,12,23);
        q.look(.15f*down,.93f*open-.51f*down);q.close(open+.79f*down);q.narrow(.74f*squint);
        q.riseBody(open-.67f*down-.32f*squint);
        q.offer(.78f*q(24,42,54,72));if(q.zy)p.mouth=.83f*open;
        break;
    }
    case ShakeOff: {
        float shake=q(12,28,43,80)*std::sin((q.t-16)*.37f),prep=q(1,16,28),finish=q(67,78,94);
        q.turn(shake*.88f);q.tilt(-.81f*shake);q.riseBody(-prep+.57f*std::abs(shake)-.70f*finish);
        q.close(q(12,21,59,75),.64f);q.bright(.5f*finish);
        if(q.zy)p.lag+=.38f*q(22,37,52,78)*std::cos((q.t-16)*.37f);
        break;
    }
    case Groom: {
        float cheek=q(9,24,70,93),stroke=q(21,34,48)+q(47,59,72);
        q.glance(.82f*cheek,-.71f*cheek);q.turn(-.35f*cheek);q.tilt(.52f*cheek);
        q.close(.95f*stroke);q.riseBody(-.47f*stroke);q.offer(.54f*cheek+.46f*stroke);
        if(!q.zy) {p.dent=.68f*stroke;p.dentX=.57f*cheek;p.dentY=-.42f*cheek+.40f*stroke;}
        break;
    }
    case Balance: {
        float wobble=q(3,31,44)-q(30,50,64)*.81f+.45f*q(52,66,81)-.19f*q(67,82,94);
        float shock=q(24,32,50,70);
        q.tilt(1.29f*wobble);q.look(-.70f*wobble,-.4f*shock);q.bright(shock);
        q.tap(-.63f*wobble,.69f*wobble);q.riseBody(-.72f*std::abs(wobble));
        break;
    }
    case CountBeats: {
        float a=q(15,24,34),b=q(36,46,56),c=q(58,68,82);
        q.turn(.46f*q(1,12,63,91));q.nod(.45f*a+.63f*b+.78f*c);
        q.tap(.72f*q(4,15,24)-a+.87f*q(47,59,68)-c,.88f*q(25,37,46)-b);
        q.smile(.94f*q(64,71,81,92));break;
    }
    case Stalk: {
        float low=q(7,30,63,82),advance=q(43,59,73,87),stop=q(74,82,95);
        q.look(.92f*q(3,17,66,93),-.77f*low);q.tuck(low);
        q.tilt(-.47f*low+1.34f*advance);q.narrow(low);q.bright(stop);
        q.riseBody(-.49f*low+.45f*stop);q.tap(.76f*q(34,48,62));
        break;
    }
    case Nestle: {
        float first=q(2,17,30),second=q(17,34,49),keep=q(36,54,77,94);
        q.tilt(-.81f*first+.56f*second-.64f*keep);
        q.turn(-.44f*first+.54f*second-.23f*keep,-.21f*keep);
        q.tuck(.65f*(first+second)+.84f*keep);q.riseBody(-.43f*keep);
        q.narrow(.58f*(first+second));q.close(keep);
        break;
    }
    case KeepWatch: {
        float peer=q(3,13,20,34)+q(65,77,86,96),away=q(21,42,58,74);
        q.look(.69f*peer-.96f*away,-.53f*peer+.22f*away);
        q.tilt(.51f*peer);q.riseBody(.53f*away-.48f*peer);
        q.narrow(.54f*away);q.close(.73f*q(79,83,89));
        break;
    }
    case SeekFriend: {
        float near=q(1,15,25,44),far=q(26,45,62,80),found=q(66,79,94);
        q.look(.78f*near-far+.86f*found,-.60f*near+.63f*far);
        q.tilt(.89f*near-.34f*far+.66f*found);
        q.riseBody(-.53f*near+.9f*far+.53f*found);q.bright(found);q.narrow(.60f*far);
        q.tap(.92f*found);break;
    }
    case EnjoyQuiet: {
        float out=q(8,31,69,94),breath=q(25,42,64),low=q(47,67,85);
        q.look(-out,.42f*breath-.30f*low);q.tilt(.45f*out);q.close(q(23,36,67,84),.79f);
        q.riseBody(.45f*breath-.67f*low);q.pulse(-.29f*out,-.052f*low);break;
    }
    case WakeStretch: {
        float low=q(1,12,25,47),up=q(29,50,59,77),blink=q(63,69,76)+.88f*q(78,82,89);
        q.close(low+blink);q.bright(.73f*up);q.riseBody(-.9f*low+up-.48f*q(68,79,94));
        q.tilt(.73f*low-.56f*up);q.look(.36f*up,.84f*up-.68f*low);
        q.offer(.91f*q(18,26,36));break;
    }
    }
}

void social(int id,Score& q) {
    const float attend=q(3,18,71,94);
    switch(id) {
    case Invite: {
        float wave=q(14,26,37)+.89f*q(35,47,60),wait=q(54,68,83,96);
        q.look(.81f*attend,.52f*wave);q.offer(wave);
        q.riseBody(.63f*wave-.32f*q(5,14,22));q.tilt(.85f*wait);q.bright(wait);
        q.smile(.93f*q(18,29,42,56));break;
    }
    case Accept: {
        float one=q(12,27,40),two=q(39,51,67),up=q(22,37,47);
        q.look(.63f*attend,.4f*up);q.nod(one+.82f*two);q.tilt(.63f*q(41,66,82,95));
        q.smile(q(19,31,62,83));q.tap(.73f*up);break;
    }
    case Refuse: {
        float no=.76f*q(8,22,36)-q(23,38,52)+.57f*q(37,52,68)-.35f*q(55,68,82);
        q.glance(.68f*attend);q.turn(no-.29f*attend,-.49f*attend);
        q.tilt(-.57f*attend);q.narrow(.58f*attend);q.close(.71f*q(16,27,49,62));
        q.tuck(.59f*q(43,63,82,95));break;
    }
    case Hesitate: {
        float want=q(5,23,34,51),but=q(35,53,68,86),maybe=q(67,81,95);
        q.look(want-.73f*but+.73f*maybe,-.77f*but);q.tilt(.80f*want-but);
        q.tap(.85f*q(12,26,31,49));q.tuck(.72f*but);
        q.bright(.70f*want);q.narrow(.46f*but);q.glance(.77f*q(53,61,73));break;
    }
    case Wait: {
        float patient=q(7,26,67,93),sigh=q(44,62,82);
        q.look(.68f*attend-.84f*q(27,36,43,55),-.58f*sigh);
        q.close(q(36,41,45),.27f);q.tilt(.31f*patient);q.riseBody(.37f*patient-.74f*sigh);
        q.tap(.43f*q(57,70,81)-.5f*q(72,80,87));break;
    }
    case AskHelp: {
        float here=q(11,23,32,46)+.81f*q(56,67,77),you=q(33,46,54,67)+.79f*q(67,82,97);
        q.look(-.62f*here+.97f*you,-.83f*here+.45f*you);q.offer(.92f*here);
        q.tilt(-.48f*here+.76f*you);q.riseBody(.54f*you-.66f*here);
        q.bright(you);q.pulse(-.62f*here,0);break;
    }
    case Offer: {
        float show=q(9,25,42,59),you=q(38,55,74,96);
        q.look(.38f*show+.86f*you,-.78f*show+.32f*you);q.offer(q(21,42,64,83));
        q.tilt(-.66f*you);q.nod(.65f*q(53,65,77));
        q.smile(.88f*q(51,63,75,92));break;
    }
    case Apologize: {
        float bow=q(16,38,60,82),peek=q(63,78,94);
        q.look(.54f*attend,-.35f*attend);q.nod(1.32f*bow);q.tilt(.49f*bow);
        q.tuck(.52f*bow);q.close(q(20,33,58,74));q.glance(.50f*peek,.79f*peek);
        q.narrow(.47f*peek);break;
    }
    case Comfort: {
        float match=q(6,31,72,94),pat=q(24,40,53)+.83f*q(53,68,80);
        q.look(.71f*attend,-.59f*match);q.tilt(.85f*match);q.riseBody(-.59f*match);
        q.offer(.89f*pat);q.nod(.39f*pat);q.smile(.91f*q(44,60,76,94));
        q.pulse(.54f*pat,-.046f*pat);break;
    }
    case Thank: {
        float high=q(2,16,28),bow=q(20,39,48,64),again=q(57,69,83);
        q.look(.49f*attend,.8f*high);q.riseBody(.73f*high);
        q.nod(1.22f*bow+.65f*again);q.smile(q(8,21,68,87));
        q.tap(.80f*high,.77f*high);break;
    }
    case Goodbye: {
        float away=q(31,53,68,89),peek=q(61,78,96);
        q.look(.61f*attend-1.62f*away+.56f*peek);q.tilt(-.78f*away+.72f*peek);
        q.offer(q(6,19,30)+.89f*q(24,37,54)+.53f*peek);
        q.smile(q(8,24,38,58));q.nod(.39f*peek);break;
    }
    case Greet: {
        float aha=q(1,14,26,41),dip=q(30,45,57),hello=q(42,58,68,91);
        q.look(.81f*attend,.5f*aha);q.bright(aha);q.tilt(.75f*aha-.31f*dip);
        q.nod(dip);q.smile(hello);q.riseBody(.93f*aha+.52f*hello);
        q.tap(hello);break;
    }
    case Acknowledge: {
        float yes=q(23,42,67);
        q.glance(q(1,12,59,91));q.turn(.61f*q(11,31,59,89));
        q.nod(.86f*yes);q.close(.90f*yes,.44f);q.riseBody(.47f*q(44,65,86));break;
    }
    case Cheer: {
        float left=q(1,14,27)+.81f*q(38,50,63),right=q(18,32,44)+q(54,69,86);
        q.look(.56f*attend,.77f*attend);q.tap(right-.37f*left,left-.37f*right);
        q.riseBody(.92f*(left+right)-.49f*attend);q.tilt(.70f*(left-right));
        q.smile(q(14,26,63,87));break;
    }
    case Tease: {
        float hunch=q(3,20,32),poke=q(19,34,40,54),absent=q(43,62,77,96);
        q.look(-.3f*hunch+poke-.88f*absent,.66f*absent);
        q.tilt(-.65f*hunch+1.19f*poke-.58f*absent);q.tuck(hunch);
        q.offer(.89f*poke);q.smile(.94f*poke);q.bright(.68f*absent);
        q.glance(.91f*q(68,78,91));break;
    }
    case Forgive: {
        float away=q(2,15,22,49),back=q(28,54,72,95),soft=q(54,71,80,96);
        q.look(-.76f*away+.78f*back,-.67f*away);q.tuck(.64f*away);
        q.narrow(.91f*away);q.glance(.89f*q(21,31,45));q.tilt(-.61f*away+.83f*back);
        q.nod(.62f*q(54,65,79));q.smile(soft);break;
    }
    case Shush: {
        float hush=q(13,34,53,73),check=q(56,74,94);
        q.look(.83f*attend-1.42f*check,-.46f*attend);q.offer(hush);
        q.narrow(.87f*hush);q.tuck(.82f*q(34,57,75,94));
        q.tilt(.52f*hush-.58f*check);q.pulse(0,-.11f*hush);break;
    }
    case Beckon: {
        float near=q(9,25,40)+q(42,57,71),pull=q(25,39,54)+q(58,71,87);
        q.look(.85f*attend-.7f*pull);q.tilt(.76f*near-.93f*pull);
        q.offer(near);q.riseBody(-.48f*near+.57f*pull);
        q.bright(.61f*pull);q.pulse(-.84f*pull,0);break;
    }
    case RequestTurn: {
        float see=q(4,18,27,49),ask=q(30,47,71,92);
        q.look(.32f*see+.91f*ask,-.61f*see+.54f*ask);
        q.bright(.91f*ask);q.offer(ask);q.riseBody(.85f*ask);
        q.tilt(-.73f*q(43,64,83));q.nod(.43f*q(66,74,84));break;
    }
    case YieldTurn: {
        float pass=q(8,32,45,70),recede=q(39,65,78,96);
        q.look(.97f*attend,-.43f*pass);q.tilt(.86f*pass-recede);q.offer(.72f*pass);
        q.tuck(.75f*recede);q.smile(.86f*recede);
        q.pulse(.65f*pass-.74f*recede,0);break;
    }
    case Encourage: {
        float steady=q(9,25,60,82),yes=q(17,31,46)+.82f*q(44,58,70);
        q.turn(.87f*attend);q.glance(.86f*attend,.33f*steady);
        q.riseBody(.87f*steady);q.nod(yes);q.smile(.96f*q(46,57,73,91));
        q.tilt(.54f*steady);q.tap(.80f*q(30,46,61));break;
    }
    case Warn: {
        float spot=q(2,14,25,41),block=q(22,38,60,79),look=q(60,76,93);
        q.look(-.85f*spot+block-.76f*look,.71f*spot);q.bright(spot+.75f*block);
        q.riseBody(.95f*spot+.45f*block);q.tilt(.85f*block);q.offer(block);
        q.narrow(look);q.pulse(.27f*block,0,.06f*block);break;
    }
    case CheckIn: {
        float study=q(7,31,59,87),dip=q(29,47,64),tip=q(55,71,89);
        q.look(.88f*attend,-.45f*study+.47f*tip);q.tilt(study-tip);
        q.nod(.69f*dip);q.narrow(.60f*dip);q.bright(.79f*tip);
        q.tap(.68f*q(12,31,46,72));break;
    }
    case Reconcile: {
        float near=q(9,33,74,96),brush=q(27,40,54)+.65f*q(53,67,81);
        q.look(.69f*attend,.40f*brush);q.tilt(.79f*near+.32f*brush);
        q.smile(q(24,41,73,90));q.riseBody(-.58f*near+.57f*brush);
        q.offer(.44f*near);q.pulse(.27f*brush,-.085f*near);break;
    }
    case KeepCompany: {
        float friendLook=q(3,14,25,54),settle=q(20,45,77,94),check=q(67,77,94);
        q.look(.76f*friendLook+.54f*check,-.31f*friendLook);
        q.tilt(.69f*settle);q.riseBody(-.58f*settle+.25f*q(47,61,74));
        q.smile(.94f*q(32,49,60,76));q.pulse(0,-.056f*settle);break;
    }
    }
}

void feeling(int id,Score& q) {
    auto& p=q.p;
    switch(id) {
    case Hurt: {
        float recoil=q(0,13,27),low=q(16,38,73,96),up=q(50,67,80);
        q.look(-.58f*recoil+.46f*up,-.72f*low);q.tilt(-.86f*recoil-.53f*low);
        q.bright(recoil);q.tuck(low);q.narrow(.93f*low);q.glance(.65f*up,.97f*up);
        q.close(.62f*q(30,36,44));break;
    }
    case Proud: {
        float puff=q(16,33,62,84),peek=q(58,70,90);
        q.look(-.46f*puff,.86f*puff);q.riseBody(1.12f*puff-.61f*q(3,17,28));
        q.tilt(-.78f*puff+.55f*peek);q.smile(.96f*q(22,37,52,66));
        q.glance(peek);q.tap(.73f*puff,.73f*puff);q.pulse(.82f*puff,.075f*puff);break;
    }
    case LetDown: {
        float hope=q(3,16,25,44),fall=q(25,47,71,95);
        q.look(.69f*hope,.63f*hope-fall);q.bright(.71f*hope);
        q.riseBody(.62f*hope-1.10f*fall);q.tilt(.46f*hope-.50f*fall);
        q.narrow(.89f*fall);q.close(.51f*q(45,53,60,70));q.tap(.82f*hope);break;
    }
    case Startled: {
        float back=q(1,13,22,40),land=q(24,38,53),still=q(38,52,64,86);
        q.look(.83f*back+.66f*still,.86f*back);q.bright(1.29f*back+.7f*still);
        q.tilt(-1.18f*back+.66f*land);q.riseBody(1.13f*back-.96f*land);
        q.close(land+.81f*q(69,76,86));q.tap(.83f*back,.97f*q(5,21,31));break;
    }
    case Bashful: {
        float hide=q(6,27,66,88),peek=q(41,53,63),retreat=q(53,68,83);
        q.look(-.94f*hide+.71f*peek,-.74f*hide+.68f*peek);q.glance(peek);
        q.tilt(.80f*hide-.69f*peek);q.tuck(hide);q.narrow(.70f*hide);
        q.smile(.65f*retreat);q.offer(.56f*hide);break;
    }
    case Relieved: {
        float up=q(2,21,31,54),release=q(32,57,72,94);
        q.look(.28f*up,.78f*up-.70f*release);q.close(q(17,33,68,87));
        q.riseBody(.80f*up-1.11f*release);q.tilt(-.37f*release);
        if(q.zy)p.mouth=.42f*q(33,44,58,69);
        q.pulse(-.31f*release,-.088f*release);break;
    }
    case Wary: {
        float afraid=q(7,22,69,94),near=q(16,26,39)-q(37,46,54)+q(54,67,80);
        q.turn(-.42f*afraid+.32f*near,-.39f*afraid);q.glance(.88f*afraid+.44f*near);
        q.tilt(-.83f*afraid);q.narrow(afraid);q.tuck(.74f*afraid);
        q.tap(-.75f*afraid,.52f*q(26,52,70));break;
    }
    case Delighted: {
        float laugh=q(14,31,66,88),trill=std::sin((q.t-22)*.32f)*laugh;
        q.smile(laugh);q.bright(.88f*q(1,10,26));q.look(.34f*laugh,.63f*laugh);
        q.riseBody(.41f*laugh+.54f*trill);q.tilt(.94f*q(6,24,41)-.71f*q(35,57,80));
        q.tap(.91f*q(23,39,54),.82f*q(45,62,81));break;
    }
    case Sulk: {
        float turn=q(9,27,73,97),huff=q(19,34,53)+.63f*q(52,67,80);
        q.look(-1.13f*turn,.41f*huff);q.glance(.96f*q(58,67,78));
        q.tilt(-.60f*turn);q.narrow(.94f*turn);p.irritation=.47f*turn;
        q.riseBody(.81f*huff-.58f*turn);q.pulse(-.58f*turn,-.09f*turn);break;
    }
    case Guilty: {
        float down=q(6,27,72,95),peek=q(28,38,46)+.74f*q(53,63,73);
        q.turn(-.62f*down+.56f*peek,-.88f*down);
        q.glance(-.57f*down+1.5f*peek,-.80f*down+1.10f*peek);
        q.tuck(down);q.tilt(.49f*peek);q.bright(peek);
        q.close(.88f*q(40,47,55)+.97f*q(69,76,88));break;
    }
    case Curious: {
        float first=q(1,14,31,45),second=q(28,48,68,91);
        q.glance(.93f*first+.84f*second,.61f*first-.64f*second);
        q.turn(.89f*q(11,33,64,94));q.tilt(-.57f*first+second);
        q.bright(first+.91f*second);q.riseBody(.49f*first+.67f*second);
        q.offer(.64f*q(41,58,71,89));break;
    }
    case Puzzled: {
        float a=q(5,19,31,48),b=q(36,53,65,81),doubt=q(72,81,94);
        q.look(.66f*(a+b),-.36f*a+.48f*b);q.tilt(a-b);q.narrow(.83f*a);
        q.bright(.90f*b);q.close(q(29,36,44)+.86f*doubt,.28f);
        q.riseBody(-.43f*a+.54f*b-.6f*doubt);break;
    }
    case Determined: {
        float low=q(3,24,37,57),steady=q(37,56,77,97);
        q.look(.76f*(low+steady),-.62f*low+.21f*steady);
        q.riseBody(-.83f*low+.72f*steady);q.narrow(.88f*low+.61f*steady);
        q.tilt(.92f*steady);q.tap(-.83f*steady,-.64f*steady);break;
    }
    case Content: {
        float smile=q(14,30,69,88),breath=q(10,35,58)-.78f*q(41,64,90);
        q.look(.28f*smile,.41f*breath);q.smile(smile);
        q.riseBody(.53f*breath);q.tilt(-.57f*q(16,51,84));q.pulse(.41f*breath,.052f*smile);break;
    }
    case Lonely: {
        float empty=q(3,21,39,69),down=q(44,65,77,95);
        q.look(.94f*empty,-.78f*down);q.tilt(.63f*empty-.54f*down);
        q.tap(.51f*q(22,34,48));q.riseBody(-.77f*down);q.narrow(.67f*down);
        q.close(.66f*q(60,67,74));q.glance(.86f*q(72,82,93));break;
    }
    }
}

void transition(int id,Score& q) {
    switch(id) {
    case Approach: {
        float ready=q(6,23,42),go=q(22,45,62,93);
        q.glance(q(2,13,59,92));q.turn(.89f*go);q.tilt(-.46f*ready+.88f*go);
        q.riseBody(-.65f*ready+.46f*go);q.tap(.81f*go);break;
    }
    case Retreat: {
        float pull=q(10,34,59,86),check=q(56,75,94);
        q.look(.83f*q(2,16,35,59)-.49f*check,.57f*pull);
        q.tilt(-pull);q.tuck(.78f*pull);q.bright(pull);q.tap(0,.88f*q(28,54,80));break;
    }
    case Brace: {
        float plant=q(14,32,62,93),press=q(43,52,71);
        q.look(.72f*plant,-.62f*plant);q.riseBody(-.74f*plant-.56f*press);
        q.tap(-.81f*plant,-.86f*plant);q.narrow(.68f*plant);q.close(.51f*press);
        q.tilt(-.49f*press);break;
    }
    case PeekAhead: {
        float peer=q(13,37,65,92),blink=q(37,44,52);
        q.glance(q(1,16,69,92),.31f*peer);q.turn(.93f*peer);
        q.tilt(peer);q.bright(.72f*peer);q.close(blink,.24f);q.riseBody(.69f*peer);break;
    }
    case Settle: {
        float sit=q(9,34,61,92),sink=q(19,33,48)-.57f*q(35,51,67);
        q.riseBody(-.70f*sit-.48f*sink);q.turn(0,-.43f*sink);
        q.close(.84f*sit);q.tilt(.58f*sink);q.pulse(-.33f*sink,0);break;
    }
    case Sidestep: {
        float shift=q(8,29,68,94),through=q(25,51,76);
        q.look(.58f*shift-1.3f*through,-.6f*through);q.tilt(-shift);
        q.tap(.8f*q(15,39,65),-.65f*shift);q.tuck(.63f*through);q.bright(through);break;
    }
    case TakeAim: {
        float line=q(9,28,70,95),size=q(27,41,56);
        q.look(.93f*line,.74f*line-.84f*size);q.narrow(line);q.tilt(.42f*size);
        q.riseBody(-.67f*line);q.pulse(-.63f*line,.09f*line);break;
    }
    case Ready: {
        float high=q(1,16,35),low=q(16,44,62,88),release=q(65,79,96);
        q.look(.57f*(high+low),.69f*high-.59f*low);q.narrow(.84f*low);
        q.riseBody(.64f*high-1.14f*low+.42f*release);
        q.tilt(-.80f*low+.40f*release);q.tap(.93f*low,-.73f*low);break;
    }
    case Flinch: {
        float start=q(1,17,35),shrink=q(9,27,41,71),peek=q(55,72,90);
        q.look(.6f*peek,.53f*start-.62f*shrink);q.close(shrink);q.bright(peek);
        q.tuck(shrink);q.tilt(-.95f*start+.54f*peek);q.riseBody(-.59f*shrink);break;
    }
    case Follow: {
        float lead=q(7,23,44),step=q(40,58,80);
        q.look(.89f*q(3,19,71,91),-.38f*lead+.23f*step);
        q.tilt(.79f*lead+.54f*step);q.tap(.85f*lead,.76f*step);
        q.riseBody(-.55f*q(27,42,62)+.43f*step);break;
    }
    case Recover: {
        float tip=q(2,21,39)-.67f*q(20,39,57)+.33f*q(41,59,78),back=q(59,73,91);
        q.tilt(1.32f*tip);q.look(-.81f*tip,-.63f*back);
        q.close(.94f*q(16,34,54));q.bright(.62f*back);q.riseBody(-.80f*std::abs(tip));break;
    }
    case GiveSpace: {
        float see=q(4,16,31,54),shift=q(25,49,74,97);
        q.look(.74f*see-.91f*shift,-.62f*shift);q.tilt(-.74f*shift);
        q.tuck(.78f*shift);q.nod(.56f*q(12,26,44));q.close(.72f*q(44,58,80));break;
    }
    case TurnBack: {
        float away=q(5,18,33),turn=q(19,44,64,90);
        q.glance(-.66f*away+q(7,25,58,92));q.turn(-.79f*away+1.32f*turn);
        q.tilt(.62f*away-.72f*turn);q.riseBody(.6f*turn);q.bright(.74f*turn);break;
    }
    case Tiptoe: {
        float soft=q(9,29,66,91);
        q.turn(.61f*soft,-.34f*soft);q.glance(.74f*soft,-.63f*soft);
        q.tuck(.63f*soft);q.narrow(.73f*soft);
        q.tap(.87f*q(12,28,45),.81f*q(47,64,83));break;
    }
    case CatchBreath: {
        float air=q(1,17,33)+.75f*q(38,54,71),out=q(18,33,50)+.90f*q(56,76,94);
        q.look(0,.66f*air-.47f*out);q.riseBody(.72f*air-.86f*out);
        q.close(.92f*out);q.narrow(.61f*air);if(q.zy)q.p.mouth=.5f*out;break;
    }
    }
}

void object(int id,Score& q) {
    switch(id) {
    case OrbShow: {
        float up=q(8,31,60,81),you=q(46,72,92);
        q.look(-.55f*up+.98f*you,.94f*up);q.tilt(-.68f*up+.65f*you);
        q.pulse(.85f*up,.10f*up,.09f*up);q.bright(up);q.offer(.56f*you);break;
    }
    case OrbAsk: {
        float track=q(7,20,35,57),ask=q(36,55,74,92);
        q.look(.59f*track+.79f*ask,track);q.bright(track+.64f*ask);q.tilt(ask);
        q.riseBody(.7f*track);q.nod(.57f*q(55,68,83));
        q.offer(.96f*q(28,49,66,82));break;
    }
    case OrbLend: {
        float back=q(3,21,39),give=q(23,46,56,76),follow=q(44,67,93);
        q.look(-.65f*back+.74f*give+.41f*follow,.72f*back+.87f*follow);
        q.tilt(-.69f*back+give);q.riseBody(-.55f*back+.76f*give);
        q.pulse(-.54f*back+.98f*give,.08f*give);q.tap(.91f*give);q.smile(.85f*follow);break;
    }
    case OrbCatch: {
        float up=q(1,17,36,56),hit=q(39,52,68),back=q(53,68,81),hold=q(62,75,95);
        q.look(.79f*up-.55f*back,up-.71f*hold);q.tilt(.74f*up-.62f*hit);
        q.bright(up);q.close(hit,.74f);q.riseBody(.58f*up-1.16f*hit+.49f*back);
        q.tap(.94f*up-.73f*hit,.77f*up-.92f*hit);q.pulse(.78f*back,-.09f*hit);break;
    }
    case OrbChase: {
        float ahead=q(3,20,31,51)+.89f*q(61,72,87),behind=q(29,51,69);
        q.look(ahead-.92f*behind,-.8f*q(3,21,68,89));
        q.tilt(.83f*ahead-.97f*behind);q.bright(behind);q.riseBody(-.69f*ahead+.51f*behind);
        q.tap(.91f*q(10,24,35),.84f*q(57,67,78));q.pulse(.68f*(ahead-behind),0);break;
    }
    case OrbHide: {
        float cover=q(14,39,72,93),peek=q(50,63,77);
        q.look(-.87f*cover+.62f*peek,-.57f*cover+.49f*peek);q.glance(.94f*peek);
        q.tuck(cover);q.tilt(-.68f*cover);q.narrow(.85f*cover);
        q.offer(.65f*q(16,31,49));q.pulse(-1.04f*cover,0,-.04f*cover);break;
    }
    case OrbLose: {
        float oops=q(15,29,45),miss=q(31,48,66),look=q(51,67,81,96);
        q.look(.65f*oops+.96f*miss-.90f*look,.84f*oops-.83f*(miss+look));
        q.riseBody(oops-.89f*miss);q.bright(oops+.96f*look);q.tilt(1.18f*miss-.71f*look);
        q.offer(miss);q.close(.75f*q(39,49,58));break;
    }
    case OrbSeek: {
        float left=q(2,19,30,46),right=q(29,49,56,77),back=q(59,75,92);
        q.look(-left+right-.62f*back,-.91f*q(4,19,71,91));
        q.narrow(.79f*(left+right));q.tilt(.87f*(right-left));
        q.tuck(.83f*q(17,35,62,83));q.tap(.81f*right,.84f*back);break;
    }
    case OrbFind: {
        float there=q(3,19,34,53),aha=q(28,44,53,73),friendLook=q(52,71,89);
        q.look(-.80f*there+.88f*friendLook,-.92f*there+.64f*aha);
        q.bright(aha);q.riseBody(-.77f*there+aha);q.smile(friendLook);
        q.tap(aha);q.pulse(.72f*aha,.07f*aha);break;
    }
    case OrbReturn: {
        float low=q(3,20,34,58),pass=q(27,48,58,80),watch=q(54,75,93);
        q.look(-.48f*low+.69f*pass+.55f*watch,-.86f*low+.51f*watch);
        q.tilt(-.51f*low+.91f*pass);q.offer(pass);q.riseBody(-.62f*low+.39f*pass);
        q.nod(.66f*watch);q.smile(.82f*watch);break;
    }
    case OrbGuide: {
        float path=q(9,28,45,69),back=q(42,57,74),again=q(61,78,96);
        q.look(.88f*path-1.08f*back+.91f*again,.46f*path+.44f*again);
        q.tilt(.81f*path-.72f*back+.64f*again);q.tap(path,.73f*back);
        q.pulse(1.32f*path+.68f*again,.098f*again);q.bright(back);break;
    }
    case OrbSoothe: {
        float near=q(11,38,69,91),rock=q(21,34,51)-q(44,63,84);
        q.look(.75f*near,-.38f*near+.48f*rock);q.tilt(.48f*near+.41f*rock);
        q.smile(.95f*q(45,58,74,91));q.riseBody(-.41f*near+.33f*rock);
        q.pulse(.81f*rock,.065f*near);q.offer(.52f*near);break;
    }
    case OrbVolley: {
        float under=q(4,24,41),load=q(28,43,55),hit=q(42,55,70),settle=q(56,71,91);
        q.look(.76f*under+.81f*settle,.76f*under+hit+.64f*settle);
        q.riseBody(-load+1.13f*hit-.72f*settle);q.tilt(-.44f*load+.74f*hit);
        q.close(.87f*hit,.24f);q.bright(settle);q.tap(hit,.81f*hit);break;
    }
    case OrbGuard: {
        float brace=q(18,35,68,92),dodge=q(6,21,36)-.66f*q(41,57,73);
        q.look(.82f*brace,-.54f*brace);q.narrow(.94f*brace);
        q.tilt(dodge);q.tuck(brace);q.tap(-.85f*brace,-.72f*brace);q.pulse(-.58f*dodge,0);break;
    }
    case OrbRecall: {
        float far=q(6,21,32,53),pull=q(27,47,66),home=q(51,70,92);
        q.look(.93f*far-.77f*home,.51f*far+.84f*pull);q.offer(far);
        q.tilt(.76f*far-.91f*pull);q.riseBody(.80f*pull-.57f*home);
        q.smile(.95f*home);q.pulse(-.66f*pull+.51f*home,-.067f*home);break;
    }
    case PropUnpack: {
        float rummage=q(7,23,37,59),out=q(35,54,74,93);
        q.look(-rummage+.68f*out,-.81f*rummage-.58f*out);q.tilt(-.88f*rummage+.81f*out);
        q.riseBody(-.84f*rummage+.55f*out);q.bright(.72f*out);q.offer(.78f*out);break;
    }
    case PropInspect: {
        float close=q(7,26,66,96),angle=q(17,30,48)-q(46,62,80);
        q.look(.67f*close-.24f*angle,-.87f*close);q.tilt(.63f*close+.57f*angle);
        q.riseBody(-.7f*close);q.narrow(.82f*q(24,42,53,69));q.bright(.81f*q(56,71,85));break;
    }
    case PropSpin: {
        float aim=q(7,29,43),strike=q(31,48,58),spin=q(45,62,74,92);
        q.look(.59f*aim+.82f*strike+.44f*spin,-.69f*q(5,23,71,88));
        q.glance(.57f*spin*std::sin((q.t-44)*.35f));q.tap(aim-.81f*strike);
        q.tilt(-.72f*aim+strike);q.riseBody(-.74f*strike);q.bright(spin);break;
    }
    case PropTap: {
        float raise=q(12,33,47)+.71f*q(50,58,65),strike=q(39,50,58)+.83f*q(58,65,78);
        q.look(.65f*q(5,18,74,92),-.56f*q(9,25,67,88));q.tap(raise-strike);
        q.tilt(.49f*strike);q.riseBody(.52f*raise-.77f*strike);q.nod(.37f*strike);
        q.narrow(.68f*strike);break;
    }
    case PropRead: {
        float page=q(4,18,71,93),scan=q(15,38,43)+q(44,67,74);
        q.look(.46f*page+.27f*scan,-.66f*page-.28f*q(40,49,70,91));
        q.glance(1.06f*scan-.76f*page);q.tilt(.50f*page);q.narrow(.48f*page);
        q.close(.79f*q(38,42,47),.28f);q.nod(.42f*q(70,77,89));break;
    }
    case PropOffer: {
        float hold=q(6,21,40),give=q(23,47,62,82),watch=q(53,72,94);
        q.look(.43f*hold+.61f*give+.58f*watch,-.77f*hold-.43f*give+.42f*watch);
        q.tilt(-.56f*hold+.85f*give);q.offer(give);q.riseBody(-.69f*hold+.47f*give);
        q.smile(.89f*watch);break;
    }
    case PropReceive: {
        float look=q(2,18,64,87),take=q(23,46,59,79),hug=q(53,71,91);
        q.look(.87f*look,-.85f*take-.48f*hug);q.bright(.78f*look);
        q.tilt(.76f*take-.65f*hug);q.offer(.84f*take);q.tuck(.71f*hug);
        q.smile(hug);break;
    }
    case PropShare: {
        float both=q(6,21,72,93),friendLook=q(29,46,53,68);
        q.look(.57f*both+.33f*friendLook,-.80f*both+friendLook);
        q.tilt(.74f*both-.63f*friendLook);q.tap(.7f*q(19,33,51));
        q.smile(.92f*q(43,56,72,88));q.nod(.56f*q(58,64,79));break;
    }
    case PropMend: {
        float low=q(5,24,67,85),push=q(28,45,58)+.76f*q(52,65,76),test=q(68,81,94);
        q.look(.69f*low+.42f*test,-.81f*low);q.narrow(.88f*low);
        q.offer(push);q.tilt(.59f*low+.43f*push-.82f*test);
        q.riseBody(-.50f*low-.47f*push+.74f*test);q.bright(test);break;
    }
    case PropStow: {
        float pick=q(11,28,40,60),pack=q(43,63,73,89),done=q(72,84,97);
        q.look(.83f*pick-.92f*pack,-.76f*(pick+pack)+.39f*done);
        q.offer(.94f*pick);q.tilt(.72f*pick-.84f*pack);q.riseBody(-.87f*pack+.53f*done);
        q.close(.83f*q(59,69,83),.66f);break;
    }
    }
}
} // namespace

const Info& info(int id) {
    static constexpr Info empty{"","",0};
    return id>=0&&id<Count?repertoire[id]:empty;
}
void apply(int id,bool zy,float u,int toward,float strength,Pose& pose,OrbPoint& ball) {
    if(id<0||id>=Count||!(u>0&&u<1&&strength>0))return;
    // zy notices sooner and overshoots a little on the way back. Contact
    // beats stay in real time for handoffs and for the shared ball.
    const float t=100*u;
    float at=t;
    // Match both time and velocity at the two shared contact boundaries.
    // A single sine used to snap the tempo as a gesture met its partner.
    auto accent=[](float x){const float v=std::sin(x);return v*v;};
    if(t<40)at+=(zy?2.35f:-1.6f)*accent(t*.07853981634f);
    if(t>75)at+=(zy?-1.12f:.64f)*accent((t-75)*.12566370614f);
    auto sample=[&](float time){
        Score q{zy,time};
        if(id<Invite)routine(id,q);
        else if(id<Hurt)social(id,q);
        else if(id<Approach)feeling(id,q);
        else if(id<OrbShow)transition(id,q);
        else object(id,q);
        return q.p;
    };
    Pose p=sample(at);
    // The eyes travel ahead of the crown. The soft hem is still catching up
    // when the crown comes to rest. Sampling local time instead of integrating
    // a spring also makes scrubbing and accelerated replay deterministic.
    const float rate=100/repertoire[id].duration;
    const Pose ahead=sample(at+.080f*rate);
    const Pose trailing=sample(at-.085f*rate);
    // Preserve each authored glance, including the turn back to the other
    // resident after an offer. Anticipate a weight change before a reply.
    detail::phrase(p,trailing,ahead,zy,.68f);
    p.gazeX+=.40f*(ahead.gazeX-p.gazeX);
    p.gazeY+=.40f*(ahead.gazeY-p.gazeY);
    if(zy){
        // Carry a little of the lobe's prior compression into release.
        // Do not displace a contact pose or a held object.
        if(id<OrbShow){
            const float release=.20f*std::clamp((t-62)/16.f,0.f,1.f);
            p.tapLeft+=release*(trailing.tapLeft-p.tapLeft);
            p.tapRight+=release*(trailing.tapRight-p.tapRight);
            p.bend+=release*(trailing.bend-p.bend);
        }
        p.lag=.67f*trailing.lag+.17f*p.lag+2.9f*(trailing.stretch-p.stretch)
              +.14f*p.tapLeft+.10f*p.tapRight-.14f*p.rub;
        p.bend=std::clamp(p.bend,-.061f,.061f);
        p.yaw=std::clamp(p.yaw,-.71f,.71f);
        p.roll=std::clamp(p.roll,-.14f,.14f);
        p.pitch=std::clamp(p.pitch,-.17f,.19f);
        p.tapLeft=std::clamp(p.tapLeft,-1.f,1.f);
        p.tapRight=std::clamp(p.tapRight,-1.f,1.f);
        p.lag=std::clamp(p.lag,-.78f,.78f);
    } else {
        if(id<OrbShow){
            const float settle=ease((t-66)/12);
            p.orbAngle+=.18f*settle*(trailing.orbAngle-p.orbAngle);
            p.orbPulse+=.29f*settle*(trailing.stretch-p.stretch);
        }
        // A grazing view foreshortens the far eyelid to a single pixel.
        // Turn partway back as a smile forms so both arcs remain legible.
        p.yaw=std::clamp(p.yaw,-.71f,.71f)*(1-.24f*std::abs(p.curl));
        p.eyeWide+=.09f*std::abs(p.curl);
        p.bend=std::clamp(p.bend,-.06f,.06f);
        p.orbRadius=std::clamp(p.orbRadius,-.108f,.108f);
        p.orbPulse=std::clamp(p.orbPulse,-.118f,.118f);
    }
    p.eyeOpen=std::clamp(p.eyeOpen,.17f,1.38f);
    p.eyeWide=std::clamp(p.eyeWide,.78f,1.26f);
    p.gazeX=std::clamp(p.gazeX,-1.f,1.f);
    p.gazeY=std::clamp(p.gazeY,-1.f,1.f);
    p.curl=std::clamp(p.curl,-1.f,1.f);
    p.stretch=std::clamp(p.stretch,-.154f,.115f);
    p.sway=std::clamp(p.sway,-.028f,.028f);
    if(toward<0){
        p.yaw=-p.yaw;p.roll=-p.roll;p.gazeX=-p.gazeX;
        p.dentX=-p.dentX;p.sway=-p.sway;p.bend=-p.bend;
        p.rub=-p.rub;p.orbAngle=-p.orbAngle;
        std::swap(p.tapLeft,p.tapRight);
    }
    const float envelope=ease(t/12)*ease((100-t)/16);
    const float weight=std::min(1.f,strength)*envelope;
    // A tired animal still finishes blinking and smiling.
    const float face=std::min(1.f,strength/.79f)*envelope;
    for(auto field:{&Pose::eyeOpen,&Pose::eyeWide,&Pose::curl,&Pose::irritation})
        pose.*field+=face*(p.*field-pose.*field);
    // Preserve small background breaths and never overwrite world-space lift,
    // rotation against a wall or taskbar contact depths.
    for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::sway,&Pose::bend,
        &Pose::gazeX,&Pose::gazeY,&Pose::tuck,
        &Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::rub,&Pose::dab,&Pose::mouth,
        &Pose::lag,&Pose::tapLeft,&Pose::tapRight,
        &Pose::orbAngle,&Pose::orbRadius,&Pose::orbPulse})
        pose.*field+=weight*(p.*field-pose.*field);
    pose.stretch=pose.stretch*(1-.78f*weight)+p.stretch*weight;
    if(!zy&&(p.orbAngle||p.orbRadius)){
        const float c=ball.x/orbX,s=(ball.z-orbZ*c)/1.26f;
        const float step=weight*p.orbAngle,a=std::cos(step),b=std::sin(step);
        const float x=c*a-s*b,y=s*a+c*b,r=1+weight*p.orbRadius;
        ball.x=orbX*x*r;
        ball.z=(orbZ*x+1.26f*y)*r;
        ball.y+=.335f*(x-c)+.415f*(y-s);
    }
}
} // namespace prune::signals
