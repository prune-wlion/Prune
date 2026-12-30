// Editable geometry deformation & satin material. All colours are in display space.
#include "nest.hlsli"
cbuffer Frame : register(b0) {
    float4 spin;       // yaw and pitch, sin/cos pairs
    float4 body;       // roll sin/cos, axial scale, lateral scale
    float4 move;       // x, y, bend, indentation
    float4 screen;     // projected model-unit scale & indentation centre
    float4 seam;       // diagonal surface marking, fixed in model space
    float4 center;
    float4 satellite;
    float4 expression;  // mouth openness and local centre, then wall rotation sin/cos
    float4 pulse;       // local orb centre and fractional change in radius
    float4 lightView;   // orthographic crop and camera-to-key shear, only while casting
    float4 mount;       // moving contact surface, yaw sine and cosine
};
float4 projectBody(float2 xy,float z) {
    float2 ndc=xy*screen.xy+center.zw;
    if(lightView.x>0) ndc=ndc*lightView.xy+lightView.zw*z;
    return float4(ndc,.5-.24*z,1);
}
struct Vertex { float3 pos : POSITION; float3 n : NORMAL; float eye : TEXCOORD; };
struct Varying {
    float4 pos : SV_POSITION;
    float3 n : NORMAL;
    float mark : TEXCOORD0;
    float eye : TEXCOORD1;
    float3 lip : TEXCOORD2;
    float3 local : TEXCOORD3;
    float3 world : TEXCOORD4;
};
// Distances on the crown before rotation. The marks share the skin's normals
// and disappear around the far side as the head turns.
static const float4 freckles[] = {
#include "zy-spots.inc"
};
float3 rotate(float3 v) {
    v.xz = spin.y*v.xz + spin.x*float2(v.z,-v.x);
    v.yz = spin.w*v.yz + spin.z*float2(v.z,-v.y);
    v.xy = body.y*v.xy + body.x*float2(-v.y,v.x);
    return v;
}
float4 bodyCamera(float3 p,out float3 world) {
    world=nestActor.xyz+p*float3(1,-1,1)*nestActor.w;
    if(nestLens.w>0)return nestProject(world);
    return projectBody(p.xy,p.z);
}
Varying vsMain(Vertex v) {
    Varying o;
    o.local=v.pos;
    o.lip=float3(v.pos.x,v.pos.y-expression.y,v.pos.z>.48 ? expression.x : 0);
    if (v.eye>1.5 && v.eye<2.5) {
        // A separate unscaled mesh. Trail the body a little during a roll.
        float3 b = v.pos + satellite.xyz + (v.pos-pulse.xyz)*pulse.w;
        b.x += .26*move.x + .5*move.z;
        b.y += move.y + 1.25*(body.z-1);
        o.pos=bodyCamera(b,o.world);
        o.n=v.n; o.mark=1; o.eye=2;
        return o;
    }
    float3 a = rotate(v.pos);
    a.xy += center.xy;
    float3 n = rotate(normalize(v.n));
    // Leave planted arms on the floor while the head turns to look.
    if (v.eye>2.5) {
        float grip = 1-smoothstep(-.91,-.30,v.pos.y);
        float3 foot = v.pos;
        foot.xz=spin.y*foot.xz+spin.x*float2(foot.z,-foot.x);
        a=lerp(a,foot,grip);
        a.y=max(a.y,min(-1,v.pos.y));
    }
    // Radial displacement, smoothly gated to the front, including both eyes.
    float2 d = a.xy-screen.zw;
    float dent = move.w*exp(-dot(d,d)*5.5);
    float push = dent*saturate(.70 + .38*a.z);
    float3 dp = float3(-11*d*push,.38*dent);
    float3 delta = -.33*a-float3(0,0,.67);
    n -= dp*(dot(delta,n)/max(.25,1-.33*push+dot(delta,dp)));
    a += push*delta;
    // Volume-preserving squash & stretch and a soft shear around the foot.
    float u = (a.y+1)*.5;
    a.x = a.x*body.w + u*u*move.z;
    a.z *= body.w;
    a.y = (a.y+1)*body.z-1;
    n.xz /= body.w;
    n.y = (n.y-n.x*u*move.z)/body.z;
    // Turn the local ground plane with the entire character, after the
    // anchored foot deformation. The same skirt now grips the wall.
    if (v.eye>2.5) {
        a.xy = expression.w*a.xy + expression.z*float2(-a.y,a.x);
        n.xy = expression.w*n.xy + expression.z*float2(-n.y,n.x);
        // Rotate the planted skirt and its normals around the same
        // moving panel after the local wall pose has been applied.
        a.xz = mount.y*a.xz + mount.x*float2(a.z,-a.x);
        n.xz = mount.y*n.xz + mount.x*float2(n.z,-n.x);
    }
    a.xy += move.xy;
    if(v.eye>2.5) a=(a+float3(0,1,0))*(1-satellite.w)-float3(0,1,0);
    o.pos=bodyCamera(a,o.world);
    o.n=n;
    o.mark=v.eye>2.5?v.pos.y:dot(float4(v.pos,1),seam);
    o.eye=v.eye;
    return o;
}
float4 psMain(Varying i) : SV_TARGET {
    float3 n=normalize(i.n);
    float l=dot(n,normalize(float3(-.40,.65,.63)));
    float3 attenuation=1;
    [branch] if(nestLens.w>0)
        attenuation-=float3(.18,.20,.145)*nestShade(i.world,l);
    n=nestViewNormal(n);
    float soft=smoothstep(-.70,1.08,l);
    float edge=pow(saturate(1-n.z),3);
    float key=saturate(dot(n,normalize(float3(-.19,.42,1))));
    if (i.eye>2.5) {
        // Broad light on the bean's single organic surface. Avoid glints.
        float3 coral=lerp(float3(165,70,88),float3(246,149,157),soft);
        coral+=float3(13,15,12)*pow(key,6);
        coral+=float3(8,13,11)*edge;
        coral+=float3(10,23,19)*smoothstep(.08,1,i.mark);
        coral*=.89+.11*smoothstep(-1,-.51,i.mark);
        float feather=clamp(.43*length(fwidth(i.local)),.004,.055);
        float edgeDist=1;
        if(i.local.x>.18 && i.local.y>-.09) {
            [unroll] for(int j=0;j<5;++j) {
                float d=length(i.local-freckles[j].xyz)-freckles[j].w;
                float join=saturate(1-abs(d-edgeDist)/.032);
                edgeDist=min(edgeDist,d)-.008*join*join;
            }
        }
        float shade=1-smoothstep(-feather,feather,edgeDist);
        coral*=lerp(float3(1,1,1),float3(.925,.703,.766),shade);
        float3 ink=lerp(float3(86,40,65),float3(97,47,71),soft);
        // The opening is a transient part of the skin's own material.
        // It shares the exact local projection and the existing face normals.
        if (i.lip.z>0 && i.eye<4.5) {
            float2 uv=i.lip.xy/float2(.101,.088);
            float d=length(uv);
            float aa=max(.008,.5*fwidth(d));
            float amount=(1-smoothstep(i.lip.z-aa,i.lip.z+aa,d))*smoothstep(0,.38,i.lip.z);
            coral=lerp(coral,ink*.86,amount);
        }
        return float4(attenuation*saturate((i.eye>4.5?ink:coral)/255),1);
    }
    float3 plum=lerp(float3(52,10,49),float3(97,26,91),soft);
    float3 berry=lerp(float3(69,14,63),float3(132,39,113),soft);
    float aa=max(.0001,fwidth(i.mark)*.65);
    float patch=1-smoothstep(-aa,aa,i.mark);
    float3 c=lerp(plum,berry,patch);
    // Wide, feathered key through a diffuser. Restrained cool rim and bounce.
    c+=float3(45,72,51)*pow(key,13)*(1-.63*patch);
    c+=float3(13,15,18)*edge*(.5+.5*soft);
    c+=float3(5,2,6)*saturate(-n.y)*saturate(-n.x+.2);
    float3 cream=float3(244,236,215)*(.81+.19*saturate(l*.56+.46));
    c=lerp(c,cream,saturate(i.eye));
    if (i.eye>1.5) {
        c=lerp(float3(76,98,8),float3(149,177,19),soft);
        c+=float3(47,45,74)*pow(key,11) + float3(9,10,8)*edge;
    }
    return float4(attenuation*c/255,1);
}
