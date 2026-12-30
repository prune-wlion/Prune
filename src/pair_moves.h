#pragma once
#include "motion.h"
#include <algorithm>
#include <cmath>

namespace prune {

// One clock for the two performers. All cues are written looking right.
// "Near" is the original fold facing the friend, even after swapping sides.
struct PairMoves {
    static constexpr int count=19;
    static constexpr float duration(int id) {
        constexpr float lengths[count]={4.8f,4.9f,4.4f,4.7f,5.1f,4.6f,4.8f,5.3f,
                                        4.6f,5.4f,4.8f,4.9f,5.6f,5.1f,4.7f,4.2f,4.4f,4.2f,4.3f};
        return id>=0 && id<count ? lengths[id] : 0;
    }
private:
    static float ease(float u) {
        u=std::clamp(u,0.f,1.f);
        return u*u*(3-2*u);
    }
    static float hold(float t,float a,float b,float c,float d) {
        return ease((t-a)/(b-a))*ease((d-t)/(d-c));
    }
    static float arch(float t,float start,float end) {
        const float u=std::clamp((t-start)/(end-start),0.f,1.f);
        return 4*u*(1-u);
    }
public:
    static Pose sample(bool little,int id,float t,int toward,float gap,float ratio) {
        const float end=duration(id);
        if(!(t>0 && t<end) || !std::isfinite(gap) || !std::isfinite(ratio) || ratio<=0) return {};
        // Eye lines depend on both real sizes. Reserve some space for the
        // other silhouette when two unequal bodies compress at close range.
        const float room=ease(gap/.19f);
        const float slope=std::clamp(1.2f*(ratio-1)/(ratio+1),-.65f,.65f);
        const float gaze=slope+(little?.088f:-.088f);
        Pose p;
        p.yaw=.36f;
        p.gazeX=.60f;
        p.gazeY=gaze;
        p.pitch=.15f*gaze;
        auto h=[&](float a,float b,float c,float d){return hold(t,a,b,c,d);};
        auto hit=[&](float a,float b,float c){return hold(t,a,b,b,c);};
        auto look=[&](float side,float height,float amount){
            p.yaw+=(.65f*side-p.yaw)*amount;
            p.pitch+=((little?.168f:.235f)*height-p.pitch)*amount;
            p.gazeX+=(side-p.gazeX)*amount;
            p.gazeY+=(height-p.gazeY)*amount;
        };
        auto lean=[&](float force) {
            if(force>0) force*=.52f+.48f*room;
            p.roll-=(little?.134f:.315f)*force;
            p.bend+=.063f*force;
        };
        auto eyes=[&](float amount,float curl) {
            p.eyeOpen+=(.20f-p.eyeOpen)*amount;
            p.eyeWide+=(1.16f-p.eyeWide)*amount;
            p.curl+=(curl-p.curl)*amount;
        };
        auto amazed=[&](float a){
            p.eyeOpen+=.345f*a;
            p.eyeWide+=.19f*a;
        };
        float nearPad=0,farPad=0;
        switch(id) {
        case 0: { // 耳边坏主意. Two whispers, then a very unsuccessful poker face.
            const float close=h(.16f,.75f,2.33f,2.81f);
            const float talk=hit(.76f,.94f,1.14f)+hit(1.12f,1.30f,1.52f)+
                             hit(1.64f,1.87f,2.05f)+hit(2,2.18f,2.39f);
            if(little) {
                const float innocent=h(2.72f,3.15f,4.03f,4.50f);
                look(.96f,gaze,close);look(-.53f,.80f,innocent);
                lean(.91f*close-.60f*innocent);
                nearPad=.92f*close;
                p.stretch=.039f*talk-.06f*close+.051f*innocent;
                p.mouth=.93f*talk; p.eyeOpen-=.42f*close;
            } else {
                const float surprise=hit(2.13f,2.45f,2.92f);
                const float laugh=h(2.64f,2.98f,3.93f,4.48f);
                const float shake=laugh*std::sin(18*t);
                look(-.33f,-.42f,close);look(.87f,gaze,surprise);
                lean(.96f*close-.84f*surprise+.28f*shake);
                p.stretch=-.061f*close+.088f*surprise+.058f*shake;
                p.eyeOpen-=.45f*close; amazed(surprise); eyes(laugh,-1);
                p.orbPulse=.091f*surprise+.044f*shake;
            }
            break;
        }
        case 1: { // 回旋喷嚏. A false start, a sneeze and a delayed sneeze back.
            const float s=t-(little?3.22f:1.61f);
            const float sniff=hold(s,-1.31f,-1.06f,-1,-.78f);
            const float breath=hold(s,-.76f,-.31f,-.16f,.04f);
            const float out=hold(s,-.14f,.035f,.12f,.43f);
            const float recoil=hit(little?1.61f:3.22f,little?1.83f:3.44f,little?2.25f:3.96f);
            lean(-.49f*sniff-.83f*breath+out-recoil);
            p.pitch+=.13f*breath-(little?.14f:.38f)*out;
            p.stretch=.054f*sniff+.109f*breath-.155f*out-.083f*recoil;
            p.gazeY+=.58f*sniff;
            eyes(.51f*sniff+.74f*breath,.84f);eyes(out,.64f);amazed(recoil);
            if(little) {nearPad=.94f*recoil;farPad=.66f*recoil;p.mouth=breath+.6f*out;p.lag=.58f*out;}
            else {
                p.lift=.096f*arch(t,3.30f,3.58f);
                p.stretch+=-.045f*hit(3.14f,3.26f,3.38f)+.103f*hit(3.27f,3.42f,3.59f)
                           -.033f*hit(3.58f,3.68f,3.85f);
                p.orbAngle=-.76f*out+.53f*recoil;
            }
            eyes(hit(3.85f,4.24f,4.73f),-1);
            break;
        }
        case 2: { // 按一下长一截. Two notches, a jam and a hard reset.
            const float one=h(.82f,1.07f,3.07f,3.42f);
            const float two=h(1.56f,1.84f,3.04f,3.31f);
            const float jam=h(2.21f,2.44f,2.81f,3.17f);
            const float drop=hit(3.20f,3.43f,3.82f);
            const float settle=hit(3.71f,3.91f,4.15f);
            if(little) {
                float press=0;
                for(float at:{.80f,1.54f,2.28f,3.04f}) {
                    nearPad+=hold(t-at,-.47f,-.24f,-.15f,0);
                    press+=hold(t-at,-.09f,.055f,.12f,.26f);
                }
                nearPad-=.88f*press;
                look(.86f,-.73f,press);p.pitch+=.12f*two;
                lean(.70f*press-.52f*drop);
                p.stretch=-.091f*press+.052f*two+.052f*drop;
                p.lag=.44f*press; p.eyeOpen-=.57f*jam; amazed(drop);
            } else {
                const float low=h(.09f,.47f,.81f,1.10f);
                p.stretch=-.138f*low+.019f*one+.099f*two-.158f*drop+.052f*settle;
                p.yaw+=.20f*one-.48f*two+.064f*std::sin(t*25)*jam;
                p.gazeY-=.77f*two; lean(.24f*one-.66f*two+.59f*drop);
                amazed(two); eyes(drop,1);
                p.orbRadius=.042f*one+.071f*two-.095f*drop;
            }
            break;
        }
        case 3: { // 脚心怕痒. An inspection, one foot, the other, then both.
            const float inspect=h(.13f,.68f,3.13f,3.54f);
            const float first=h(.72f,.98f,1.24f,1.53f), second=h(1.56f,1.84f,2.04f,2.28f);
            const float both=h(2.29f,2.54f,3.06f,3.52f);
            const float protest=h(3.29f,3.72f,4.06f,4.48f);
            if(little) {
                const float wriggle=both*std::sin(19*t);
                nearPad=first+.79f*both+.20f*wriggle;
                farPad=second+.79f*both-.20f*wriggle;
                lean(-.92f*first+.92f*second+.51f*wriggle+.54f*protest);
                p.stretch=.064f*(first+second)+.036f*wriggle-.105f*protest;
                p.lag=-.40f*wriggle;
                look(first-second,-1,first+second);eyes(both,-1);
                p.eyeOpen-=.54f*protest; p.irritation=.75f*protest;
            } else {
                look(.95f,-1,inspect); p.pitch-=.16f*inspect;
                lean(.95f*inspect-.81f*protest);
                p.stretch=-.128f*inspect+.067f*(first+second)+.064f*protest;
                p.orbAngle=1.07f*first-.83f*second+.40f*both*std::sin(12*t);
                eyes(.66f*both,-1);look(-.72f,.84f,protest);
            }
            break;
        }
        case 4: { // 绝交三秒. Both refuse to look. Two missed truce attempts.
            const float sulk=h(.23f,.63f,3.28f,3.86f);
            const float peek=little?h(2.18f,2.53f,2.77f,3.10f):h(1.07f,1.43f,1.63f,1.96f);
            const float away=sulk-.88f*peek;
            const float meet=hit(3.43f,3.90f,4.40f);
            look(-1,.37f,away);look(.96f,gaze,peek);
            if(!little)p.yaw-=.61f*away;
            lean(-.78f*sulk+.84f*peek+.70f*meet);
            p.stretch=.061f*away-.078f*peek-.082f*meet;
            p.irritation=.81f*away;p.eyeOpen-=.66f*away;
            if(little)farPad=.79f*away;
            eyes(h(3.83f,4.13f,4.50f,4.92f),-1);
            break;
        }
        case 5: { // 倒带重来. zy reverses the exact three silhouettes and orbit.
            const float forward=ease((t-.36f)/1.67f), rewind=ease((t-2.35f)/1.23f);
            const float u=forward-rewind;
            const float first=hold(u,.01f,.22f,.26f,.48f);
            const float turn=hold(u,.25f,.56f,.64f,.91f);
            const float last=ease((u-.69f)/.28f);
            if(little) {
                nearPad=h(.10f,.32f,.42f,.70f)+h(3.24f,3.54f,3.61f,3.90f);
                farPad=h(1.78f,2.11f,2.32f,2.71f);
                lean(.91f*nearPad-.91f*farPad);
                p.stretch=.072f*turn-.091f*last;
                look(.56f,-.74f,first);look(.79f,.68f,turn);eyes(last,-1);
            } else {
                p.orbAngle=4.50f*u;
                p.stretch=-.14f*first+.107f*turn-.058f*last;
                lean(.86f*first-.92f*turn+last);
                p.yaw+=.31f*first-.96f*turn+.21f*last;
                p.pitch+=.19f*turn-.26f*first;
                amazed(turn); eyes(last,-1);
            }
            look(0,0,h(3.54f,3.89f,4.12f,4.44f));
            break;
        }
        case 6: { // 空气拔河. Alternate pulling and being pulled, then both let go.
            const float set=h(.10f,.61f,3.27f,3.57f);
            const float tug=h(.62f,1.11f,1.28f,1.74f)-h(1.41f,1.86f,2.17f,2.53f)
                           +.72f*hit(2.32f,2.62f,2.94f);
            const float strain=h(2.63f,2.94f,3.27f,3.49f);
            const float release=hit(3.28f,3.62f,4.01f);
            const float pull=(little?-tug:tug)+strain*(.72f+.10f*std::sin(28*t));
            lean(.31f*set-.99f*pull-1.05f*release+.48f*hit(3.84f,4.10f,4.44f));
            p.stretch=-.068f*set-.072f*pull-.103f*release;
            p.pitch+=.086f*pull-.13f*release;p.yaw+=.22f*set;
            p.irritation=.60f*set;p.eyeOpen-=.50f*set;
            if(little){nearPad=.90f*set;farPad=-.65f*set+.93f*release;p.lag=.34f*pull;}
            else {p.orbAngle=.79f*pull;p.orbRadius=-.08f*strain;}
            amazed(hit(3.44f,3.89f,4.47f));
            break;
        }
        case 7: { // 拍合照. First one, then the other misses the picture.
            const float face=h(.14f,.54f,4.53f,5.06f);
            const float snap1=h(.49f,.88f,1.36f,1.81f),snap2=h(1.87f,2.22f,2.75f,3.13f);
            const float check=hit(1.31f,1.69f,2.03f)+hit(2.72f,3.14f,3.61f);
            const float wrong=little?snap2:snap1;
            const float final=h(3.36f,3.81f,4.44f,4.93f);
            look(0,0,face);look(.88f,gaze,check);
            lean(.78f*snap1-.72f*snap2+.94f*final);
            p.stretch=.06f*(snap1+snap2)-.139f*wrong+.039f*final;
            if(little){nearPad=.97f*(snap1+final);farPad=.97f*(snap2+final);}
            p.eyeOpen-=.44f*check;eyes(wrong,1);eyes(final,-1);
            break;
        }
        case 8: { // 软弹跷跷板. Each landing loads the other side.
            constexpr float beats[]={.64f,1.21f,1.78f,2.35f,2.82f,3.29f};
            float low=0,high=0,lag=0,compression=0;
            for(int i=0;i<6;++i) {
                const float u=t-beats[i];
                const float press=hold(u,-.27f,-.02f,.023f,.27f);
                if(little==bool(i%2)) {
                    high+=press;
                    if(!little){
                        // Nearly 9 body heights/s² on each of the three
                        // throws. Lower arcs return sooner, then take weight.
                        const float half=i==0?.174f:.1415f;
                        p.lift+=(i==0?.136f:.09f)*arch(u,-half,half);
                        compression+=hold(u,-half-.16f,-half-.06f,-half-.04f,-half+.065f)
                                    +hold(u,half,half+.078f,half+.09f,half+.21f);
                    }
                } else {
                    low+=press;
                    lag+=hold(u,-.112f,.06f,.10f,.36f);
                }
            }
            const float stop=hit(3.43f,3.70f,4.06f);
            lean(.66f*low-.49f*high);
            p.stretch=.096f*high-.141f*low-.078f*stop-.085f*compression;
            p.pitch+=.09f*low-.11f*high;
            p.gazeY+=.53f*low-.52f*high;
            if(little){nearPad=farPad=.88f*high-.70f*low;p.lag=.46f*lag-.32f*high;}
            else p.orbPulse=.072f*high;
            eyes(.61f*low,.67f); eyes(h(3.49f,3.83f,4.08f,4.37f),-1);
            break;
        }
        case 9: { // 互相扇风. A tired fan gets a turn in the breeze.
            const float fan=h(.19f,.58f,1.87f,2.44f);
            const float breeze=h(.45f,.93f,2.21f,2.69f);
            const float tired=h(1.97f,2.44f,2.84f,3.29f);
            const float back=h(2.56f,3.10f,4.30f,4.87f);
            const float cool=h(2.88f,3.47f,4.46f,5.07f);
            if(little) {
                nearPad=fan*(.39f+.60f*std::sin(13*t))-.45f*tired;
                farPad=.69f*cool;
                p.stretch=.039f*fan*std::cos(13*t)-.139f*tired+.055f*cool;
                p.mouth=.79f*tired; p.lag=.26f*fan*std::sin(13*t);
                lean(.62f*fan-cool*(.75f+.24f*std::sin(10*t)));
                p.eyeOpen-=.63f*tired; eyes(cool,-1);
            } else {
                lean(-breeze*(.77f+.22f*std::sin(13*t))+.51f*back);
                p.pitch+=.125f*breeze; p.stretch=.052f*breeze-.05f*tired;
                p.orbAngle=1.9f*back*std::sin(5.2f*(t-2.57f));
                p.yaw+=.52f*back*std::sin(10*t);
                eyes(breeze,-1);amazed(tired);
            }
            break;
        }
        case 10: { // 比比谁高. Independent sizes decide who tiptoes.
            const bool shorter=ratio>1 || (ratio==1 && little);
            const float measure=h(.12f,.55f,2.30f,2.82f);
            const float tip=h(.58f,1.18f,1.47f,1.86f)+h(1.80f,2.13f,2.51f,2.98f);
            const float help=h(2.29f,3.06f,3.82f,4.38f);
            const float together=h(2.91f,3.46f,3.84f,4.49f);
            if(shorter) {
                p.stretch=.115f*tip+.069f*together;
                look(.69f,1,measure); lean(-.41f*tip+.58f*together);
                p.eyeOpen-=.44f*tip;
                if(little)nearPad=farPad=.88f*tip;
            } else {
                p.stretch=.052f*measure-.165f*help;
                look(.79f,-.90f,measure);p.pitch-=.09f*help;
                lean(.84f*help);
                if(little)nearPad=.76f*measure;
                else p.orbRadius=-.09f*help;
            }
            eyes(together,-1);
            break;
        }
        case 11: { // 气跑哪去了. zy exhales in two spurts and sucks it all back.
            const float intake=hit(.14f,.67f,1.16f);
            const float blow=h(.71f,.99f,1.40f,1.64f)+h(1.74f,1.97f,2.30f,2.56f);
            const float lag=little?0:.135f;
            const float transfer=hold(t-lag,.87f,1.37f,3.18f,3.76f)*.48f+
                                 hold(t-lag,1.91f,2.42f,3.09f,3.47f)*.52f;
            const float reverse=h(2.78f,3.17f,3.49f,3.89f);
            const float flop=hit(3.59f,3.92f,4.33f);
            if(little) {
                p.mouth=.58f*intake+.97f*blow+.93f*reverse;
                p.stretch=.105f*intake-.155f*transfer+.105f*flop;
                p.lag=.37f*blow-.45f*flop; nearPad=farPad=.94f*reverse;
                lean(-.54f*intake+.77f*blow-.79f*reverse);
                eyes(.68f*blow,.88f);amazed(flop);
            } else {
                p.stretch=.113f*transfer-.161f*flop;
                p.orbPulse=.118f*transfer; p.orbRadius=.099f*transfer-.10f*flop;
                lean(-.73f*blow+.90f*reverse);
                amazed(transfer);eyes(flop,1);
            }
            break;
        }
        case 12: { // 木头人. zy checks twice, then catches Prune halfway through a turn.
            const float away=h(.12f,.64f,1.35f,1.65f)+h(2.02f,2.39f,2.95f,3.28f)+
                             h(3.53f,3.91f,4.08f,4.36f);
            const float caught=h(4.16f,4.45f,4.83f,5.31f);
            if(little) {
                look(-1,.36f,away);lean(-.73f*away+.62f*caught);
                nearPad=.71f*away; farPad=.82f*caught;
                p.stretch=-.081f*away+.071f*caught;
                eyes(away,.85f);amazed(caught);
            } else {
                const float first=h(.66f,1.18f,1.27f,1.54f);
                const float second=h(2.40f,2.77f,2.87f,3.08f);
                const float last=h(3.94f,4.23f,4.65f,4.98f);
                p.yaw+=.35f*first-1.18f*second-.97f*last;
                lean(first-.90f*second-last);
                p.stretch=-.119f*first+.103f*second-.142f*last;
                p.orbAngle=-.99f*first+.77f*second;
                eyes(first+second,-1);amazed(last);look(0,-.84f,caught);
            }
            break;
        }
        case 13: { // 地板暗号. Two taps. A pause to listen. Three answers.
            const float listen=little?h(1.75f,2.26f,3.79f,4.21f):h(.24f,.75f,1.74f,2.22f);
            const float taps=hit(.75f,.93f,1.13f)+hit(1.21f,1.39f,1.59f);
            const float answer=hit(2.36f,2.58f,2.79f)+hit(2.83f,3.04f,3.24f)+hit(3.29f,3.49f,3.74f);
            const float knock=little?taps:answer;
            const float hear=little?answer:taps;
            look(.63f,-1,listen);
            lean(listen-.42f*hear);p.pitch-=(little?.06f:.26f)*listen;
            p.stretch=-.14f*listen-.103f*knock+.05f*hear;
            if(little)nearPad=h(.21f,.56f,.76f,.95f)+h(.97f,1.12f,1.22f,1.40f)-.63f*taps;
            else {p.pitch-=.32f*answer;p.orbPulse=.085f*answer;}
            p.eyeOpen-=.52f*listen;amazed(hear);eyes(h(4,4.33f,4.55f,4.87f),-1);
            break;
        }
        case 14: { // 你看后面. zy points past Prune and acts innocent on the return.
            const float point=h(.12f,.55f,1.28f,1.67f);
            const float turn=h(.83f,1.57f,2.42f,2.97f);
            const float fooled=h(2.93f,3.29f,3.95f,4.38f);
            if(little) {
                const float giggle=h(1.39f,1.79f,2.39f,2.78f);
                nearPad=point; p.mouth=.81f*point;
                look(.95f,.71f,point);look(-.66f,.67f,fooled);
                lean(.97f*point-.63f*fooled);p.stretch=.065f*point+.050f*std::sin(t*18)*giggle;
                amazed(point);eyes(giggle,-1);
            } else {
                look(-.99f,.63f,h(.61f,1.17f,2.30f,2.79f));
                p.yaw-=1.65f*turn;p.yaw+=.24f*fooled;
                p.stretch=.086f*turn-.088f*fooled;
                lean(-.56f*turn+.74f*fooled);
                amazed(point);p.irritation=.89f*fooled;p.eyeOpen-=.67f*fooled;
            }
            break;
        }
        default: { // Four private click codes. Repeat the players' four accents first.
            constexpr bool beanPart[4][4]={{false,true,true,false},{true,false,false,true},
                                            {false,false,true,true},{true,true,false,false}};
            float push=0,load=0,answer=0,hand=0;
            for(int k=0;k<4;++k) {
                const float u=t-(.46f+.48f*k);
                const float accent=hold(u,-.13f,0,.03f,.225f);
                if(little==beanPart[id-15][k]){
                    const float before=hold(u,-.30f,-.16f,-.125f,.005f);
                    load+=before;push+=accent;
                    hand+=(k%2?-1:1)*(before-.67f*accent);
                } else answer+=hold(u,.015f,.145f,.173f,.313f);
            }
            p.stretch=.068f*load-.125f*push+.046f*answer;
            lean(.56f*push-.44f*answer);
            p.pitch+=.07f*load-.114f*push;eyes(.65f*push,-1);
            if(little) {
                nearPad=.5f*(load-.67f*push+hand);
                farPad=.5f*(load-.67f*push-hand);
                p.lag=.38f*push-.19f*load;
            } else {p.roll+=.25f*hand;p.orbPulse=.116f*push;}
            const float launch=hit(2.18f,2.45f,2.74f);
            const float finish=h(2.68f,3.15f,3.60f,end-.21f);
            if(id==15) { // PZZP — zy winds up Prune's spring, Prune springs open.
                const float hop=arch(t,2.49f,2.89f);
                const float hitFloor=hit(2.78f,2.95f,3.18f);
                if(little) {
                    nearPad+=launch;farPad+=hop;
                    lean(-hop);p.gazeY+=.87f*hop;p.stretch+=.11f*hop-.098f*hitFloor;
                } else {
                    p.stretch+=-.143f*hit(2.17f,2.34f,2.49f)+.057f*hit(2.37f,2.53f,2.79f)
                        -.128f*hit(2.89f,2.99f,3.16f)+.026f*hit(3.06f,3.20f,3.39f);
                    p.lift=.189f*hop;
                    p.orbAngle=1.12f*hit(2.49f,2.75f,3.11f);
                    p.roll+=.34f*hop*std::sin(15.7f*(t-2.49f));
                }
                amazed(hop);eyes(finish,-1);
            } else if(id==16) { // ZPPZ — a two-sided curtain call from the original skirt.
                const float open=h(2.36f,2.71f,3.53f,4.07f);
                if(little) {
                    nearPad+=open;farPad+=h(2.60f,2.94f,3.63f,4.18f);
                    p.stretch+=.106f*open-.146f*launch;
                    look(0,.46f,open);eyes(finish,-1);
                } else {
                    lean(-open);p.stretch-=.128f*open; p.orbAngle=-1.34f*launch;
                    look(.94f,.84f,open);amazed(open);
                }
            } else if(id==17) { // PPZZ — Prune tips to one side, zy catches the tilt on two pads.
                const float pass=h(2.22f,2.57f,2.65f,3.08f);
                const float catchNear=hit(2.61f,2.94f,3.30f);
                const float catchFar=hit(2.99f,3.34f,3.75f);
                if(little) {
                    nearPad+=catchNear;farPad+=catchFar;
                    lean(catchNear-catchFar);
                    p.stretch-=.122f*catchNear+.08f*catchFar;
                } else {
                    lean(pass);p.roll-=.30f*pass;
                    p.orbAngle=-1.18f*pass+.9f*catchFar;
                    p.stretch+=.08f*pass-.111f*catchNear;
                }
                look(.77f,-.91f,catchNear+catchFar);eyes(.88f*finish,-1);
            } else { // ZZPP — the pads freeze and the fruit slowly turns its back.
                const float turn=h(2.21f,2.96f,3.31f,3.97f);
                if(little) {
                    nearPad+=turn;farPad+=.68f*turn;
                    p.stretch+=.099f*launch-.157f*finish;
                    p.eyeOpen-=.58f*finish;lean(-finish);
                } else {
                    p.yaw+=2.78f*turn;p.stretch-=.093f*launch;
                    p.orbAngle=2.22f*turn;
                    eyes(hit(3.40f,3.88f,4.17f),-1);
                }
            }
            break;
        }
        }
        if(little) {
            p.tapLeft=std::clamp(toward<0?nearPad:farPad,-1.f,1.f);
            p.tapRight=std::clamp(toward<0?farPad:nearPad,-1.f,1.f);
        }
        p.pitch=std::clamp(p.pitch,little?-.17f:-.56f,little?.19f:.30f);
        p.yaw=std::clamp(p.yaw,little?-.70f:-3.15f,little?.70f:3.15f);
        p.roll=std::clamp(p.roll,little?-.14f:-.64f,little?.14f:.64f);
        p.bend=std::clamp(p.bend,-.067f,.067f);
        p.eyeOpen=std::clamp(p.eyeOpen,.17f,1.40f);
        p.eyeWide=std::clamp(p.eyeWide,.79f,1.28f);
        p.gazeX=std::clamp(p.gazeX,-1.f,1.f);
        p.gazeY=std::clamp(p.gazeY,-1.f,1.f);
        p.stretch=std::clamp(p.stretch,-.165f,.116f);
        p.mouth=std::clamp(p.mouth,0.f,1.f);
        // Keep both starts and ends neutral, including interrupted samples
        // from the exactly opposite side. Eye heights have a rest value of 1.
        const float weight=hold(t,0,.27f,end-.32f,end);
        const float dir=toward<0?-weight:weight;
        for(auto f:{&Pose::yaw,&Pose::roll,&Pose::bend,&Pose::gazeX,&Pose::orbAngle})p.*f*=dir;
        for(auto f:{&Pose::pitch,&Pose::stretch,&Pose::lift,&Pose::gazeY,&Pose::curl,&Pose::lag,
                    &Pose::mouth,&Pose::irritation,&Pose::tapLeft,&Pose::tapRight,
                    &Pose::orbRadius,&Pose::orbPulse})p.*f*=weight;
        p.eyeOpen=1+weight*(p.eyeOpen-1);
        p.eyeWide=1+weight*(p.eyeWide-1);
        return p;
    }
};
} // namespace prune
