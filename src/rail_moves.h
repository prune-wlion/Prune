#pragma once
#include "motion.h"
#include "terrain_types.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace prune::terrain {
// Three observations per physical situation. Revisit a seam without
// replaying the same inspection. Counts are local, transient and RNG-free.
struct RailStudies {
    std::array<unsigned,4> visits{};
    int pick(bool zy,const Surface& edge,double room,double height,bool crossed){
        int group=0;
        if(zy)group=edge.kind==Kind::Under?3:vertical(edge.kind)?2:room<height?1:0;
        else group=crossed?3:room<height?2:edge.interior==Interior::Divider?1:0;
        return 3*group+int(visits[group]++%3);
    }
    // Keep the original inspections in rotation. On alternate visits the
    // profile is selected by support geometry, never by a periodic timer.
    std::array<unsigned,4> contacts{};
    int arrival(bool zy,const Surface& edge,double room,double height,bool crossed){
        const bool wall=vertical(edge.kind),under=edge.kind==Kind::Under;
        const int group=zy?(under?3:wall?2:0):((room<height||crossed)?1:0);
        const unsigned visit=contacts[group]++;
        if(!(visit&1))return pick(zy,edge,room,height,crossed);
        const int base=group==0?12:group==3?20:17;
        const int count=group==2?3:group==3?2:5;
        return base+int((visit/2)%count);
    }
    struct Response {
        int id=-1;
        float phase=0,side=1,intensity=1;
        bool live()const{return id>=0&&phase<1.54f;}
        void step(float dt){if(live())phase+=dt*(id>=32?2.34f:1.86f);}
    };
    struct Drift {
        Response active,tail;
        float travel=0,run=0,still=0,fade=0;
        int direction=0;
    } drift;
    std::array<unsigned,3> passages{};
    void reset(){drift={};}
    bool moving()const{return drift.active.live()||drift.fade>0;}
    // Integrate verified displacement rather than inferred pointer speed.
    // Positive travel is pressure toward the body in the local support frame.
    void transport(double dx,double dy,double turn,int h){
        drift.travel-=float((dx*std::sin(turn)+dy*std::cos(turn))/std::max(1,h));
    }
    void follow(double seconds,bool allowed,float side){
        auto& d=drift;
        const float dt=std::clamp(float(seconds),0.f,.2f);
        d.active.step(dt);d.tail.step(dt);
        d.fade=std::max(0.f,d.fade-dt/.115f);
        auto finish=[&](){
            if(d.active.live()){
                d.tail=d.active;d.fade=1;d.active={};
            }
        };
        const float travel=d.travel;d.travel=0;
        if(!allowed){finish();d.still=d.run=0;d.direction=0;return;}
        auto begin=[&](int direction){
            const float inherited=d.active.id>=0?d.active.intensity:1.f;
            finish();
            const int group=direction>0?0:direction<0?1:2;
            const float gain=direction?std::clamp(.62f+std::abs(travel)*6.f,.64f,1.f):inherited;
            d.active={22+group*5+int(passages[group]++%5),0,side,gain};
            d.direction=direction;d.run=0;
        };
        if(std::abs(travel)>.0001f){
            d.still=0;
            if(travel*d.run<0)d.run=0;
            d.run+=travel;
            if(d.fade<=0&&std::abs(d.run)>=.065f&&d.run*d.direction<=0)begin(d.run>0?1:-1);
        }else{
            d.still+=dt;
            if(d.still>=.095f&&d.fade<=0){
                if(d.direction)begin(0);
                d.run=0;
            }
        }
    }
    void balance(Pose& p,bool zy,float available=1)const{
        const auto draw=[&](Response r,float mix){
            if(mix>0&&r.live())add(p,zy,r.id,r.phase,r.side,r.intensity*mix*available);
        };
        draw(drift.tail,drift.fade);
        draw(drift.active,1);
    }
    // The primary inspection owns the contact and roll. Layer only local
    // weight, face and native side folds, without moving the support pin.
    static void add(Pose& p,bool zy,int motif,float t,float side,float gain){
        auto smooth=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3-2*v);};
        auto beat=[&](float start,float peak,float end){
            return gain*smooth((t-start)/(peak-start))*smooth((end-t)/(end-peak));};
        const float glance=beat(.02f,.19f,.47f),touch=beat(.35f,.59f,.78f),
                    wait=beat(.53f,.86f,1.19f),returning=beat(.96f,1.15f,1.47f),
                    last=beat(1.14f,1.31f,1.54f),blink=beat(1.12f,1.21f,1.32f);
        auto look=[&](float x,float y){p.gazeX+=side*x;p.gazeY+=y;};
        auto tip=[&](float yaw,float pitch){p.yaw+=side*yaw;p.pitch+=pitch;};
        auto lean=[&](float w){p.bend+=side*w;};
        auto close=[&](float w,float curl){
            // Preserve enough thickness for the plum's cream eyelids at
            // small sizes, including compression during a moving contact.
            p.eyeOpen*=1-(!zy&&motif>=12?std::min(.81f,w):w);p.curl+=curl*w;
        };
        if(!zy){
            switch(motif){
            case 0: // follow the orbit back up
                look(-.49f*glance,.82f*returning);tip(.13f*wait,.14f*last);break;
            case 1: // weigh it, then give a satisfied slow blink
                p.stretch-=.045f*wait;close(returning,-.7f);tip(0,.13f*last);break;
            case 2: // listen, then look beyond the hand
                lean(-.065f*glance);tip(-.16f*touch+.23f*returning,0);
                p.eyeWide+=.22f*wait;break;
            case 3: // measure the join from both ends
                tip(-.23f*glance+.09f*wait,-.12f*touch);look(-.85f*glance-.55f*last,0);break;
            case 4: // feel the seam twice through the green hand
                p.orbPulse+=.17f*beat(.61f,.73f,.84f)+.13f*beat(.86f,.96f,1.06f);
                p.stretch-=.04f*touch+.05f*wait;close(blink,.32f);break;
            case 5: // squint along a fine line and pull back
                close(.59f*wait,0);tip(.11f*touch,-.14f*wait);
                lean(-.08f*returning);p.eyeWide+=.18f*last;break;
            case 6: // short edge: check behind first
                tip(-.29f*glance,0);look(-.98f*glance,.53f*wait);p.stretch+=.035f*returning;break;
            case 7: // settle into the safer half
                lean(.051f*glance+.07f*wait);p.stretch-=.043f*returning;close(.8f*blink,-.6f);break;
            case 8: // hold breath, peek back at the drop
                p.stretch+=.041f*touch;tip(-.32f*returning,-.18f*last);look(-1.04f*returning,-.61f*last);break;
            case 9: // came from below: glance at the takeoff point
                look(-1.1f*glance,-.82f*glance);tip(-.22f*glance,-.09f*glance);close(blink,-.8f);break;
            case 10: // little recoil, spring back into a proud pose
                lean(-.073f*glance);p.stretch+=.052f*returning-.04f*last;
                tip(0,.20f*returning);close(.85f*last,-1);break;
            case 11: // look for another shelf above
                tip(.16f*wait,.23f*returning);look(.15f*wait,1.05f*returning+.49f*last);
                p.eyeWide+=.21f*returning;break;
            case 12: // the eye leads the green hand, then returns to the point of contact
                tip(.26f*glance-.23f*wait,.13f*glance-.19f*touch);
                look(.55f*glance-.76f*wait,.94f*glance);
                p.orbPulse+=.19f*wait;close(.74f*last,-.84f);break;
            case 13: // hold still to listen through the contact, turn to the other side
                p.stretch-=.052f*touch;lean(-.061f*glance);
                close(.74f*touch,.54f);tip(-.43f*returning,-.17f*wait);
                look(-1.18f*returning,.25f*last);break;
            case 14: // hand presses, abdomen yields and the crown follows one beat later
                p.orbPulse-=.12f*touch;lean(.064f*touch-.101f*wait);
                p.stretch+=.043f*glance-.074f*wait+.025f*returning;
                tip(0,-.17f*wait+.22f*last);close(.83f*returning,-.94f);break;
            case 15: // a slow shoulder roll tracing an ellipse with the gaze
                lean(-.093f*glance+.046f*wait-.071f*last);
                look(-.86f*glance+.39f*touch-.75f*returning,.74f*glance-.45f*touch+.79f*last);
                tip(-.16f*glance+.14f*wait,.16f*last);break;
            case 16: // deliberate pause, then a brisk double take across the ledge
                close(.91f*glance,.57f);p.eyeWide+=.25f*touch;
                tip(-.34f*wait+.21f*last,.18f*touch);look(-1.36f*wait,.49f*returning);
                p.orbPulse+=.18f*returning-.09f*last;break;
            case 17: // mark the safe side with the hand before checking the drop
                lean(.068f*wait);p.orbPulse+=.17f*touch;
                tip(-.48f*returning,-.25f*returning);look(-1.3f*returning,-.86f*returning);
                p.eyeWide+=.27f*last;break;
            case 18: // catch a wobble with the hand, then draw back inside
                lean(-.10f*glance+.095f*touch-.061f*wait+.058f*returning);
                tip(-.23f*glance,.13f*wait);p.stretch-=.068f*touch;
                close(.77f*wait,.34f);p.orbPulse-=.17f*touch;break;
            case 19: // the green hand stays put as the crown sights a landing above
                tip(-.39f*touch,.29f*wait);look(-1.37f*touch,1.48f*wait);
                p.stretch+=.082f*wait;p.eyeOpen+=.24f*wait;
                p.orbPulse+=.17f*beat(.85f,1.f,1.14f);break;
            case 20: // nearly nose over the lip, shut the eyes and recoil
                tip(-.38f*glance,.21f*touch-.28f*glance);look(-1.14f*glance,-.94f*glance);
                p.stretch+=.054f*glance-.065f*touch;lean(.086f*touch);
                close(touch,.26f);p.eyeWide+=.24f*returning;break;
            case 21: // test the last sliver of room and approve with two nods
                p.eyeOpen-=.55f*touch;lean(.059f*glance-.086f*touch);
                tip(.14f*touch,-.16f*wait+.14f*returning-.12f*last);
                p.orbPulse+=.18f*wait;close(.96f*blink,-1);break;
            case 22: // load arrives under the centre, eyes catch up with the ceiling
                p.stretch-=.068f*glance-.052f*wait;
                close(.70f*glance,.46f);p.eyeWide+=.3f*touch;
                tip(0,.27f*touch);look(0,.96f*wait);p.orbAngle-=.37f*touch;break;
            case 23: // reel the orbit in, shelter the brow, check the leading side
                p.orbRadius-=.074f*glance;p.orbPulse+=.18f*touch;
                p.orbAngle+=.49f*touch-.18f*returning;
                lean(-.084f*touch);tip(.28f*wait,-.14f*touch);look(.66f*wait,.82f*last);break;
            case 24: // vertical watch: eyes climb, fall back and pick up a new point
                look(-.53f*glance,1.13f*glance-.81f*touch+1.21f*returning);
                tip(-.21f*glance+.19f*returning,.13f*wait);
                close(.76f*wait,.33f);p.stretch+=.053f*last;break;
            case 25: // counter-twist under uneven pressure, the green hand lags behind
                lean(.11f*glance-.10f*touch+.044f*returning);
                tip(-.27f*touch+.21f*wait,0);look(-.73f*touch,0);
                p.orbAngle-=side*(.46f*wait-.23f*last);
                p.stretch-=.04f*touch;break;
            case 26: // compact, hold, then ride the rise with a closed-eye smile
                p.stretch-=.061f*touch-.05f*returning;
                close(.96f*wait,-.93f);tip(.18f*glance,.19f*wait);
                p.orbPulse+=.19f*wait;p.orbRadius+=.081f*returning;break;
            case 27: // the orbit hangs behind while the plum looks for its footing
                p.orbAngle+=.57f*glance;p.orbRadius+=.09f*touch;
                tip(.16f*touch,-.28f*wait);look(.34f*touch,-1.08f*wait);
                p.eyeWide+=.26f*glance;lean(-.076f*wait);break;
            case 28: // a fast glance back at the old height, then down the other side
                tip(-.32f*glance+.29f*returning,.21f*glance-.16f*returning);
                look(-.83f*glance+.85f*returning,.97f*glance-.71f*returning);
                close(.87f*touch,.32f);p.stretch-=.052f*last;break;
            case 29: // gather the orbit with a wary half squint and hug the ledge
                p.orbRadius-=.071f*touch;p.orbAngle-=.51f*wait;
                p.stretch-=.095f*touch;lean(.084f*wait);
                close(.61f*wait,0);tip(.19f*touch,-.2f*last);break;
            case 30: // shoulders trail, the hand counters a sideways drift
                lean(-.097f*touch+.093f*returning);
                tip(.14f*glance-.36f*wait,-.17f*last);
                p.orbAngle+=side*(.56f*touch-.23f*wait);
                p.orbPulse+=.2f*wait;look(-.87f*wait,-.64f*last);break;
            case 31: // float with the fall, release the breath in two steps
                p.stretch+=.051f*glance-.081f*wait+.027f*last;
                tip(0,.23f*touch-.19f*returning);
                p.orbRadius+=.094f*glance-.063f*wait;
                close(.98f*wait,-.94f);p.eyeWide+=.18f*last;break;
            case 32: // brake the orbit in two arcs; eyes arrive a fraction later
                p.orbAngle+=side*(.43f*glance-.29f*touch+.12f*returning);
                p.orbPulse+=.17f*touch-.07f*wait;
                tip(.21f*touch-.14f*wait,0);look(.82f*touch,-.42f*returning);break;
            case 33: // flatten, nod, spring through into a relieved smile
                p.stretch-=.079f*glance-.068f*touch+.032f*wait;
                tip(0,-.22f*glance+.12f*touch);close(.89f*wait,-1);
                p.orbRadius+=.074f*last;break;
            case 34: // rock back on the planted side without rolling off the pin
                lean(-.123f*glance+.09f*touch-.046f*wait);
                tip(.32f*glance-.20f*touch,-.12f*wait);
                p.eyeWide+=.21f*glance;look(-.66f*returning,0);
                p.orbAngle-=side*.34f*wait;break;
            case 35: // is it still moving? check the ledge, then the old height
                look(0,-1.02f*glance+.96f*returning);
                tip(-.13f*touch,-.21f*glance+.20f*returning);
                p.eyeOpen-=.52f*touch;p.stretch+=.048f*returning;break;
            case 36: // hold the green hand close and let the breath out slowly
                p.orbRadius-=.067f*touch;p.orbPulse+=.16f*glance;
                lean(.067f*touch);p.stretch+=.062f*glance-.073f*returning;
                close(.92f*touch,.91f);tip(-.19f*last,0);break;
            }
            return;
        }
        float& lead=side>0?p.tapRight:p.tapLeft;
        float& trail=side>0?p.tapLeft:p.tapRight;
        switch(motif){
        case 0: // one more drumming fold
            lead+=.52f*returning-.46f*last;p.lag+=.19f*last;break;
        case 1: // feel texture from one side to the other
            lean(.058f*touch-.066f*wait);look(-.81f*wait,0);tip(-.17f*returning,0);break;
        case 2: // melt into a comfortable perch
            p.tuck+=.23f*wait;p.stretch-=.045f*returning;close(returning,-.87f);break;
        case 3: // tuck the outside edge
            trail-=.39f*wait;lean(.077f*wait);p.tuck+=.25f*returning;break;
        case 4: // lean over, flinch and replant
            look(-.97f*glance,-.74f*glance);tip(-.22f*glance,0);
            p.lag+=.26f*touch-.19f*wait;lead-=.32f*returning;break;
        case 5: // check the remaining width with the rear fold
            trail+=.59f*returning-.36f*last;tip(-.27f*returning,0);close(.87f*blink,.2f);break;
        case 6: // brace on the wall and look out
            trail-=.31f*touch;tip(.21f*wait,.14f*returning);look(.21f*wait,.81f*returning);break;
        case 7: // alternate pressure along the wall
            lead-=.33f*glance+.24f*wait;trail-=.32f*returning;
            lean(.081f*touch-.045f*returning);p.lag+=.18f*last;break;
        case 8: // pause to test the next reach
            p.stretch+=.047f*wait;lead+=.57f*returning;lean(.064f*returning);
            close(.66f*last,.13f);break;
        case 9: // both lobes tighten in sequence overhead
            lead-=.32f*touch;trail-=.38f*wait;p.lag-=.32f*returning;close(blink,.5f);break;
        case 10: // watch the floor underneath
            tip(-.18f*wait,.21f*returning);look(-.75f*wait,1.15f*returning);
            p.eyeWide+=.22f*last;break;
        case 11: // damp a pendulum with a delayed rear catch
            lean(.081f*touch-.072f*wait+.038f*returning);
            trail-=.35f*last;p.lag+=.32f*wait-.27f*returning;break;
        case 12: // trailing lobe knocks twice against a planted front fold
            lead-=.34f*wait;trail+=.55f*touch-.38f*wait+.67f*returning-.42f*last;
            tip(-.24f*returning,0);p.lag+=.26f*last;break;
        case 13: // peer underneath a raised fold and then cover it shyly
            trail-=.43f*wait;lead+=.68f*wait;
            tip(.17f*touch,-.21f*wait);look(.21f*touch,-.80f*wait);
            p.tuck+=.14f*returning;p.stretch-=.04f*returning;close(.89f*last,-.6f);break;
        case 14: // belly settles first while the crown still looks up
            p.tuck+=.11f*glance;p.lag-=.27f*touch;p.stretch-=.063f*wait;
            tip(0,.22f*touch);look(-.48f*wait,1.36f*touch);
            p.lag+=.35f*returning;close(returning,.84f);break;
        case 15: // one planted lobe rolls the soft skirt from back to front
            trail-=.53f*glance;lead-=.34f*wait;
            lean(-.084f*glance+.10f*touch-.079f*returning);
            p.lag+=.33f*touch-.33f*wait+.22f*returning;
            tip(.16f*wait,-.15f*returning);close(.69f*blink,-1);break;
        case 16: // little lookout: lift the crown, freeze, duck behind the skirt
            p.stretch+=.086f*glance-.067f*returning;
            p.eyeWide+=.29f*glance;tip(-.31f*touch,.11f*glance);
            look(-1.15f*touch,.98f*glance);p.tuck+=.15f*returning;
            trail-=.30f*last;break;
        case 17: // brace the far lobe and feel around a wall corner
            trail-=.48f*glance+.42f*wait;lead+=.78f*touch-.48f*returning;
            lean(.086f*touch-.055f*returning);look(.55f*wait,.94f*touch);
            tip(.24f*wait,.13f*touch);break;
        case 18: // lean out to check the route below; cling closer on the return
            tip(-.35f*touch,.18f*glance);look(-1.47f*touch,.68f*glance);
            p.stretch+=.081f*glance-.083f*wait;
            lead-=.40f*glance;trail-=.55f*returning;p.lag-=.16f*wait;close(blink,.46f);break;
        case 19: // short suction ladder, the crown follows the higher grip
            lead+=.61f*glance-.43f*touch+.72f*returning-.37f*last;
            trail-=.59f*returning;lean(.12f*returning);
            p.lag+=.31f*glance-.32f*touch+.24f*last;
            tip(.18f*returning,0);p.eyeWide+=.23f*last;break;
        case 20: // hang from both lobes and test how far the dome can stretch
            trail-=.38f*touch;lead-=.47f*wait;
            p.stretch+=.094f*wait-.061f*returning;
            p.lag+=.38f*touch-.26f*returning;
            look(-.52f*glance,1.46f*wait);close(.91f*last,-1);break;
        case 21: // upside down, shift the load to one side and suppress a sneeze
            lead-=.46f*glance;trail-=.51f*wait;
            lean(.11f*glance-.09f*wait);tip(-.21f*wait,-.13f*returning);
            close(.95f*touch,.27f);p.stretch-=.073f*touch-.082f*wait;
            p.eyeWide+=.31f*wait;trail+=.58f*last;break;
        case 22: // two-stage suction, then spring the crown up
            lead-=.63f*glance;trail-=.68f*touch;
            p.stretch-=.072f*touch-.082f*wait;p.eyeWide+=.26f*wait;
            tip(0,.21f*wait);p.lag+=.32f*returning;break;
        case 23: // let one side peel back before reattaching it
            trail-=.65f*touch;lead+=.93f*touch-.63f*wait;
            look(.77f*touch,-.89f*touch);tip(.24f*touch,-.17f*touch);
            lean(-.085f*glance+.097f*wait);close(.86f*blink,.32f);break;
        case 24: // roll a compression wave from the pushed side to the far shoulder
            p.lag-=.33f*glance-.45f*touch+.23f*wait;
            lean(.087f*touch-.114f*wait+.05f*last);
            lead-=.44f*touch;trail+=.72f*glance-.55f*wait;
            tip(-.23f*wait,0);p.eyeOpen-=.44f*returning;break;
        case 25: // duck, look into the direction of travel, then part the skirt
            p.stretch-=.067f*glance;close(.82f*glance,.17f);
            tip(-.22f*touch,.25f*wait);look(-.5f*touch,1.13f*wait);
            p.lag+=.4f*returning;lead-=.61f*returning;trail-=.65f*returning;break;
        case 26: // a delighted double pat, only one lobe raised at a time
            lead+=.93f*glance-.68f*touch-.42f*wait;
            trail-=.43f*glance-.88f*wait+.63f*returning;
            p.stretch+=.06f*glance+.056f*wait;
            close(.92f*wait,-1);p.lag+=.26f*last;break;
        case 27: // stretch down between two anchored folds, then tuck back in
            lead-=.63f*touch;trail-=.63f*touch;
            tip(0,-.23f*touch);look(0,-.99f*wait);
            p.eyeWide+=.32f*touch;p.lag+=.32f*glance-.49f*wait;
            p.stretch-=.086f*returning;break;
        case 28: // look over one shoulder and test the trailing suction
            tip(-.37f*glance,.21f*glance);lean(.1f*touch);
            trail+=.87f*touch-.66f*wait;lead-=.60f*touch;
            p.lag+=.25f*wait;close(.88f*returning,.35f);break;
        case 29: // alternating anchors arrest a small sideways skid
            lean(.13f*glance-.11f*touch+.078f*wait);
            lead-=.65f*glance-.73f*touch+.4f*wait;
            trail+=.82f*glance-.67f*touch+.59f*wait-.46f*returning;
            tip(-.22f*wait,0);p.eyeWide+=.28f*glance;break;
        case 30: // enjoy a moment of lightness, then settle skirt first
            p.stretch+=.046f*glance-.11f*returning;
            close(.96f*touch,-1);tip(.19f*wait,.19f*touch);
            p.lag+=.44f*wait-.36f*returning;
            lead-=.51f*returning;trail-=.53f*last;break;
        case 31: // first fold scouts below, the other holds until the head catches up
            trail-=.61f*glance+.58f*wait;lead+=.76f*glance-.65f*touch;
            p.lag+=.34f*touch;lean(.108f*touch);
            look(.88f*touch,-.82f*wait);tip(.28f*wait,-.14f*wait);
            p.eyeOpen-=.54f*last;break;
        case 32: // skirt pancakes first and the crown follows, with one soft overshoot
            lead-=.67f*glance;trail-=.69f*glance;
            p.stretch-=.097f*touch-.069f*wait+.026f*last;
            p.lag+=.35f*glance-.41f*touch+.23f*returning;
            close(.85f*touch,.32f);break;
        case 33: // the rear lobe comes loose and must feel for the surface again
            lead-=.57f*touch;trail+=.91f*glance-.74f*touch+.41f*wait-.36f*last;
            lean(.093f*glance-.06f*wait);tip(-.29f*touch,0);
            look(-.82f*touch,-.66f*touch);p.eyeWide+=.20f*wait;break;
        case 34: // catch the tilt with a fan of folds and peek over the high side
            lean(.122f*glance-.089f*touch+.046f*returning);
            lead-=.62f*glance;trail-=.64f*touch;
            p.lag+=.43f*touch-.33f*wait;
            tip(.21f*wait,.16f*wait);look(.56f*wait,.72f*returning);break;
        case 35: // freeze upright, blink, check both sides in order
            p.stretch+=.093f*glance-.059f*wait;p.eyeWide+=.27f*glance;
            close(.93f*touch,.24f);tip(.34f*wait-.28f*last,0);
            look(.75f*wait-.76f*last,0);break;
        case 36: // calm down with a single soft pat and a settling smile
            lead+=.93f*touch-.70f*wait;trail-=.51f*touch;
            p.stretch-=.07f*wait;p.lag+=.36f*returning;
            tip(0,-.15f*touch+.15f*returning);close(.96f*returning,-1);break;
        }
        lead=std::clamp(lead,-1.f,1.f);trail=std::clamp(trail,-1.f,1.f);
    }
};
}
