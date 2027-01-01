#pragma once
#include "playthings.h"

namespace prune::life::toy {
// Convert the tool's handle or strike point back to the real orbital sphere.
// Invert the same sway, squash and bend as vsMain. Don't spawn a second ball.
inline void assist(const Possession& p,const Placement& body,const Pose& pose,OrbPoint& orb){
    const float t=p.u,h=float(body.height()),radius=orbRadius*h*.5f*(1+pose.orbPulse);
    const float hit=bump(t,.385f,.505f,.59f)+bump(t,.59f,.66f,.769f);
    const float reach=gate(t,.04f,.266f,.774f,.957f);
    float x=p.x,y=p.y,z=p.depth*.01f*h;
    int side=p.x>body.x()?1:-1;
    float amount=reach;
    switch(p.item){
    case 0:case 3:case 11:case 14:
        amount=p.grip;x=p.anchorX-side*radius*.58f;y=p.anchorY+radius*.22f;z=.49f*h;break;
    case 2:
        amount=gate(t,.055f,.237f,.34f,.47f)+gate(t,.71f,.828f,.898f,.988f);
        x=body.x()+side*(.34f+.052f*bump(t,.26f,.32f,.41f))*h;
        y=p.floor-.207f*h;z=.39f*h;break;
    case 7: {
        auto key=sculpt::rotate({0,0,37-4*hit},{-.34f,.54f,0});
        key=sculpt::rotate(key,angles(p))*(.01f*p.size);
        x+=p.direction*key.x;y+=key.y-h*.19f*(1-hit);z+=key.z+radius+h*.105f*(1-hit);break;}
    case 8:
        amount=gate(t,.06f,.24f,.415f,.54f)+gate(t,.767f,.869f,.905f,.99f);
        x-=side*(radius+.065f*h)*std::cos(t*13);y-=.35f*p.size+radius;
        z+=.105f*h;break;
    case 10:
        x-=side*.04f*h*(1-hit);
        y-=(.257f-.069f*hit)*p.size+radius+(1-hit)*h*.16f;
        z+=p.size*.165f;break;
    case 12:case 16:case 18:case 19:
        amount=gate(t,.104f,.352f,.50f,.66f);
        x-=side*(.38f*p.size+radius-.078f*h*hit);
        y-=h*(.132f-.078f*hit);
        z+=.04f*h;break;
    default:return;
    }
    const float bx=2*((x-body.x())/h-.26f*pose.sway-.5f*pose.bend);
    const float by=2*((body.y()-y)/h-pose.lift-.625f*pose.stretch);
    // Carry the satellite up and over the eyes if it starts on the far side.
    float arc=4*amount*(1-amount)*std::clamp(std::abs(orb.x-bx)-.3f,0.f,1.f);
    auto blend=[&](float a,float b){return a+(b-a)*amount;};
    orb.x=blend(orb.x,std::clamp(bx,-1.29f,1.29f));
    orb.y=std::clamp(blend(orb.y,by)+.94f*arc,-1.10f,1.53f);
    orb.z=blend(orb.z,2*z/h);
}
// Repair partners have different jobs regardless of who asked for help.
// The plum holds the shaft. Two short breaths test it before the release.
inline void mend(const Possession& prop,const Exchange& link,bool zy,int side,Pose& p){
    const float t=prop.u;
    float take=gate(t,.05f,.24f,.76f,.98f);
    float breath=bump(t,.25f,.35f,.45f)+bump(t,.42f,.52f,.64f);
    float read=bump(t,.56f,.76f,.97f);
    float track=link.mended&&prop.item==0?6.2831853f*step(t,.51f,.95f):0;
    p.gazeX+=side*.22f*read*std::sin(track);
    p.gazeY+=read*(link.mended?.38f*std::cos(track):-.52f);
    p.pitch+=read*(link.mended?.14f:-.135f);
    p.yaw+=side*.24f*take;
    p.roll+=side*(link.tryingAgain?-.14f:.083f)*take;
    p.curl+=read*(link.mended?-.70f:.18f);
    p.eyeOpen*=1-.43f*read;
    if(zy){
        p.mouth=std::max(p.mouth,.86f*breath);
        p.bend+=side*.067f*breath;
        p.stretch-=.058f*breath;
        (side>0?p.tapRight:p.tapLeft)+=.55f*take;
    }else p.stretch-=.034f*take;
}
// Per-item contact score. The partner is not a mirrored copy of the player.
// A signed impulse leans the body, raises the native lobe and changes the eyes.
inline void respond(const Possession& prop,bool zy,bool lead,int dir,Pose& pose){
    float t=prop.u;
    auto b=[&](float a,float at,float end){return bump(t,a,at,end);};
    auto g=[&](float a,float at,float end,float off){return gate(t,a,at,end,off);};
    const float press=b(.39f,.505f,.60f)+.74f*b(.59f,.66f,.765f);
    const float two=tail(t,.505f,34,9)+.67f*tail(t,.655f,31,10);
    float lean=0,down=0,tap=0,smile=0,wide=0,shut=0,nod=0,puff=0,look=0;
    const float held=g(.06f,.25f,.81f,.97f);
    const float watch=g(.22f,.42f,.68f,.90f);
    const float meet=b(.469f,.633f,.79f);
    const float delight=b(.63f,.79f,.94f);
    if(lead){
        switch(prop.item){
        case 0: // inhale, blow, peek to see how fast it is spinning
            lean=press-.71f*b(.19f,.34f,.46f);puff=press;
            down=.82f*press-.64f*b(.19f,.36f,.49f);shut=.8f*press;
            tap=.78f*held;smile=delight;break;
        case 1:
            puff=b(.29f,.439f,.585f);lean=puff-.56f*meet;down=puff;
            nod=.72f*tail(t,.456f,26,5);wide=meet;tap=b(.69f,.79f,.87f);break;
        case 2:
            tap=b(.172f,.26f,.34f)-b(.29f,.335f,.415f)+b(.72f,.855f,.962f);
            lean=b(.23f,.339f,.48f)-.92f*b(.715f,.87f,.955f);
            down=lean+.7f*meet;wide=meet;shut=b(.813f,.881f,.929f);break;
        case 3:
            lean=-.91f*held*std::sin((t-.22f)*30);tap=.68f*held+.33f*lean;
            nod=-lean;shut=b(.498f,.57f,.65f);smile=delight;break;
        case 4:
            down=.66f*held;lean=.87f*watch;tap=press;
            look=.7f*held*std::sin((t-.32f)*17);wide=meet;
            shut=b(.49f,.526f,.58f);smile=delight;break;
        case 5:
            lean=.71f*g(.14f,.29f,.55f,.67f)-.81f*b(.56f,.68f,.78f);
            tap=.78f*held;wide=g(.25f,.41f,.53f,.62f);shut=b(.62f,.7f,.758f);
            look=.52f*std::sin(15*t)*watch;smile=delight;break;
        case 6:
            lean=watch;tap=.69f*press;nod=-.74f*held*std::cos((t-.22f)*12);
            down=.46f*nod;shut=b(.73f,.767f,.82f);break;
        case 7:
            lean=press-.76f*two;tap=-press+two;down=press-.37f*two;
            wide=delight;nod=.75f*two;break;
        case 8:
            lean=-b(.18f,.31f,.427f)+b(.295f,.427f,.52f)
                +.71f*watch*std::sin(32*t)+.8f*b(.818f,.91f,.965f);
            tap=lean;down=.43f*lean;wide=b(.70f,.84f,.927f);
            look=.58f*std::cos(32*t)*watch;break;
        case 9:
            lean=watch-.95f*delight;down=.7f*watch-1.28f*b(.645f,.745f,.85f);
            shut=b(.53f,.62f,.76f);nod=.76f*tail(t,.72f,32,11);smile=b(.84f,.895f,.968f);break;
        case 10:
            tap=b(.23f,.365f,.48f)-press+.87f*b(.524f,.58f,.65f);nod=press-.6f*two;
            down=nod;lean=.54f*press;smile=delight;break;
        case 11:
            lean=-.88f*b(.16f,.33f,.45f)+.92f*press-.6f*two;
            tap=.87f*held-1.73f*press;down=lean;shut=.81f*press;wide=delight;break;
        case 12:
            lean=.95f*watch-1.38f*meet;tap=b(.24f,.49f,.57f);
            wide=meet;shut=b(.535f,.563f,.62f);smile=delight;break;
        case 13:
            lean=b(.21f,.341f,.51f)-.94f*meet+.81f*b(.73f,.821f,.925f);
            tap=lean;down=.86f*lean;nod=-.9f*watch;wide=meet;
            shut=b(.788f,.825f,.891f);break;
        case 14:
            lean=.87f*std::sin((t-.23f)*27)*held;tap=.77f*held;nod=lean;
            down=.55f*lean;shut=.63f*watch;smile=delight;break;
        case 15:
            down=b(.19f,.30f,.38f)-b(.29f,.398f,.50f)+.80f*b(.58f,.66f,.784f);
            tap=-down;lean=.56f*down;wide=watch;shut=b(.61f,.664f,.726f);
            smile=delight;break;
        case 16:
            lean=.81f*press-1.04f*two;tap=lean;down=.62f*press;
            wide=b(.586f,.712f,.806f);nod=-two;smile=b(.79f,.855f,.94f);break;
        case 17:
            lean=watch;down=.55f*held;tap=.65f*held+.33f*press;
            look=-.58f*meet;nod=.67f*b(.605f,.713f,.795f);
            wide=b(.56f,.642f,.728f);smile=delight;break;
        case 18:
            lean=.87f*b(.20f,.462f,.58f)-.57f*meet;
            tap=press;shut=b(.457f,.54f,.625f);down=.78f*delight;smile=delight;break;
        case 19:
            lean=.89f*b(.26f,.49f,.562f)-meet;tap=b(.33f,.49f,.53f)-meet;
            down=.7f*press-1.54f*meet+delight;wide=meet;
            shut=b(.542f,.568f,.62f);smile=delight;break;
        }
    }else{
        float follow=b(.52f,.706f,.86f);
        lean=.58f*watch;wide=.54f*follow;smile=.79f*b(.718f,.842f,.957f);
        switch(prop.item){
        case 0:case 14: lean=-.9f*press;shut=press;down=.65f*two;break;
        case 1:case 2: tap=meet;lean=meet-.8f*follow;down=meet;wide=meet;break;
        case 3:case 10:case 11:down=tail(t,.545f,33,7)+tail(t,.71f,31,10);
            tap=-down;nod=down;shut=.77f*std::max(0.f,down);break;
        case 4:case 17:lean=follow;look=.56f*follow*std::sin(17*t);nod=delight;break;
        case 5:lean=meet-follow;nod=-meet;wide=meet;break;
        case 6:case 8:lean=.84f*std::sin(t*(prop.item==6?11:27))*watch;nod=follow;break;
        case 7:case 16:lean=.82f*two;tap=.8f*delight;break;
        case 9:case 12:lean=follow;shut=.69f*follow;nod=.59f*delight;break;
        case 13:case 15:nod=-watch;tap=meet;wide=watch;down=-.65f*meet;break;
        case 18:shut=b(.50f,.587f,.646f);lean=delight;down=delight;break;
        case 19:lean=-follow;down=-.85f*follow;wide=follow;break;
        }
    }
    auto lim=[](float x){return std::clamp(x,-1.f,1.f);};
    pose.roll=std::clamp(pose.roll-dir*.194f*lean,-.31f,.31f);
    pose.yaw=std::clamp(pose.yaw+dir*(.34f*held+.15f*lean),-.81f,.81f);
    pose.pitch=std::clamp(pose.pitch-.21f*nod,-.29f,.29f);
    pose.bend=std::clamp(pose.bend+dir*.073f*lean,-.095f,.095f);
    pose.stretch=std::clamp(pose.stretch-.098f*down,-.174f,.141f);
    pose.eyeOpen=std::clamp(pose.eyeOpen+.34f*wide-.86f*shut-.78f*smile,.15f,1.38f);
    pose.curl=lim(pose.curl+.8f*shut-.96f*smile);
    pose.gazeX=lim(pose.gazeX+dir*look);
    if(zy){
        float& arm=dir>0?pose.tapRight:pose.tapLeft;
        arm=lim(arm+.96f*tap);pose.mouth=.92f*puff;
        pose.lag=lim(pose.lag+.30f*two+.32f*tap);
    }else{
        pose.orbPulse=std::clamp(pose.orbPulse+.11f*tap,-.15f,.15f);
        pose.orbAngle+=dir*.62f*puff;
    }
}
}

