// Same projection, deformation and physical depth as the desktop bodies.
// Geometry only. No texture resources, image quads or sampled sprites.
#include "nest.hlsli"
cbuffer Stage : register(b1) {
    float4 stage;  // 2 / span X,Y, light pass, mirrored direction
    float4 lamp;   // 1 / shadow extent, shear along the incident light
    float4 film;   // world units per pixel, stage midpoint
    float4 contact;// floor height, penumbra, shadow texel pitch, reserved
};
Texture2D<float> lightDepth:register(t0);
SamplerState depthSampler:register(s0);
float2 lightUV(float3 q) {
    return .5+(q.xy+lamp.zw*q.z)*lamp.xy;
}
// The light sees the same deformed geometry as the camera. In the skewed
// orthographic projection, depths are comparable along each incoming ray.
float shadeAt(float3 q,float bias) {
    float2 uv=lightUV(q);
    float2 r=contact.y*lamp.xy;
    float occluded=0;
    [unroll] for(int y=-1;y<=1;++y)
    [unroll] for(int x=-1;x<=1;++x){
        float blocker=(.5-lightDepth.SampleLevel(depthSampler,uv+r*float2(x,y),0))*400;
        float d=blocker-q.z;
        float weight=(x==0?2:1)*(y==0?2:1);
        occluded+=weight*smoothstep(bias,bias+contact.y*1.6,d)*(1-smoothstep(15,68,d));
    }
    return occluded/16;
}
// This pass only shades pixels occupied by a pet. A separate depth-only
// rendering of the pets subsequently lets the toys receive their shadows.
float4 receiverPS(float4 pixel:SV_POSITION):SV_TARGET {
    float2 q=pixel.xy*film.xy-film.zw;
    float2 inset=(film.zw-abs(q))/film.xy;
    float a=.27*shadeAt(float3(q,(.5-pixel.z)*400),.36);
    a*=smoothstep(0,3,min(inset.x,inset.y));
    return float4(float3(.14,.066,.16)*a,a);
}
struct Solid {
    float3 p:POSITION;
    float3 n:NORMAL;
    uint rgb:COLOR;
    float alpha:TEXCOORD0;
    uint finish:TEXCOORD1;
};
struct Sample3D {
    float4 p:SV_POSITION;
    float3 n:NORMAL;
    float4 tint:COLOR;
    nointerpolation uint finish:TEXCOORD1;
    float3 fabric:TEXCOORD2;
    nointerpolation uint portal:TEXCOORD3;
    float section:SV_ClipDistance0;
};
Sample3D propVS(Solid v) {
    Sample3D o;
    o.p=float4((stage.x*v.p.x-1)*stage.w,1-stage.y*v.p.y,.5-v.p.z/400,1);
    if(stage.z>0){
        float2 q=(v.p.xy-film.zw)*float2(stage.w,1);
        o.p.xy=(lightUV(float3(q,v.p.z))-.5)*float2(2,-2);
    }
    o.n=float3(v.n.x*stage.w,-v.n.y,v.n.z);
    o.section=1;
    o.portal=0;
    if(nestLens.w>0){
        // The upper byte is a physical wall group, ignored by desktop props.
        // Lower only the near wall through the floor, in both camera and key.
        uint group=v.rgb>>24;
        float facing=nestLens.x*nestDepthScale.z;
        float side=nestLens.y*nestDepthScale.z;
        if((group>=1 && group<=3)||group==6){
            float visibility=(group==1 ? facing : group==6 ? -facing : group==2 ? -side : side);
            float reveal=smoothstep(.008,.17,visibility+.23*(1-nestDepthScale.z));
            if(group==1||group==6)reveal=smoothstep(-.18,.04,visibility+.23*(1-nestDepthScale.z));
            o.section=v.p.y-421+425*reveal;
            // Sunlight enters from the open section. Do not switch off the
            // whole key light as the fourth wall rises behind the furniture.
            if(group==6 && nestLens.w>1.5)o.section=-1;
        }
        if(group==5){
            // Retire the leading floor edge under the bevel at zero yaw.
            o.section=218-18*smoothstep(.987,1,facing)-v.p.z;
        }
        if(group==4){
            // A turned lip sits flush with the open face. It recedes
            // into the four rails as the camera moves off axis.
            float show=smoothstep(.987,1,facing);
            float2 offset=v.p.xy-216;
            float border=max(abs(offset.x),abs(offset.y));
            v.p.xy=216+offset*((216-(216-border)*show)/max(border,1));
            o.section=show-.005;
        }
        o.p=nestProject(v.p);
        if(nestDoor.w>0 && nestLens.w<1.5){
            // The porch is viewed about the hinge. Preserve clip-space w so
            // the two passes agree on the exact point on the moving panel.
            float dw=-(v.p.z-nestDoor.z)*nestDoor.w;
            o.p.xy+=(nestDoor.xy-216)*float2(1,-1)*(dw/216);
            o.p.z+=.5*dw;
            o.p.w+=dw;
        }
        if(group==8||group==9){
            // Exterior geometry shares the lens, full depth, and MSAA
            // buffer. The inward-facing portal must survive the wall cut.
            o.portal=group;
            float outward=group==9?1:-1;
            float visibility=-outward*facing;
            float reveal=smoothstep(-.18,.04,visibility+.23*(1-nestDepthScale.z));
            o.section=nestLens.w>1.5 ? -1 : min(outward*v.p.z-214,visibility+214*nestDepthScale.x-.0001);
            if(reveal<=0)o.section=-1;
        }else if((group==1||group==6)&&v.finish==9&&abs(abs(v.p.z)-214)<.001&&v.alpha<.9){
            // The translucent tint is a backing for transmitted light.
            // Leave Z available behind the window for real exterior objects.
            // Opaque frame and mullions retain their actual depth.
            o.p.z=.9999*o.p.w;
        }
        o.n=float3(v.n.x,-v.n.y,v.n.z);
    }
    o.tint=float4(float3((v.rgb>>16)&255,(v.rgb>>8)&255,v.rgb&255)/255,v.alpha);
    o.finish=v.finish;
    o.fabric=v.p;
    return o;
}
void casterPS(Sample3D s) {
    // Glass, luminous effects, ink on the skin and the ground's penumbra
    // should not leave opaque silhouettes on nearby faces.
    clip(s.tint.a-.60);
    if(s.finish==3||s.finish==4||s.finish==5||s.finish==9)discard;
}
// The two flat faces of the leaf can pass through grazing incidence.
// Comparing every neighbour with the centre depth creates dark lines on
// the door itself. Measure height above the actual plane at each texel.
// The signed distance stays finite even when the panel is edge-on.
float doorShade(float3 world,float3 normal,float incidence) {
    float3 plane=normal*float3(1,-1,1);
    float d=plane.z-dot(plane.xy,nestShear);
    float2 texel=(nestLight(world)+.5)*768;
    int2 center=int2(floor(texel));
    float2 f=frac(texel)-.5;
    float sum=0;
    // Quadratic weights keep contact continuous across shadow texels.
    float2 low=.5*(.5-f)*(.5-f);
    float2 mid=.75-f*f;
    float2 high=1-low-mid;
    float rayScale=1/(max(.05,incidence)*nestLightBox.w);
    [unroll] for(int y=-1;y<=1;y++)
    [unroll] for(int x=-1;x<=1;x++){
        float2 delta=(float2(x,y)-f)*(nestLightBox.z/768.);
        float z=(.5-nestDepth.Load(int3(center+int2(x,y),0)))*1024;
        float height=dot(plane.xy,delta)+(z-world.z)*d;
        float weight=(x<0?low.x:x>0?high.x:mid.x)*(y<0?low.y:y>0?high.y:mid.y);
        float penumbra=1-smoothstep(.060,.242,height*rayScale);
        sum+=weight*smoothstep(.070,.56,height)*penumbra;
    }
    return .68*sum*smoothstep(.04,.41,incidence);
}

float4 propPS(Sample3D s): SV_TARGET {
    if(nestLens.w>0 && nestLens.x*nestDepthScale.z>.987) {
        float r=25*smoothstep(.987,1,nestLens.x*nestDepthScale.z);
        float2 edge=max(abs(s.fabric.xy-216)-(216-r),0);
        clip(r*r-dot(edge,edge)+.01);
    }
    [branch] if(s.portal!=0) {
        // Intersect the ray at the actual glass plane. This is the inverse
        // of nestProject for both the orthographic and perspective lens:
        // the eye at infinity is represented without dividing by perspective.
        bool roundWindow=s.portal==9;
        float wall=roundWindow?214:-214;
        float3 view=float3(-nestLens.y*nestDepthScale.z,-nestDepthScale.w,nestLens.x*nestDepthScale.z);
        float3 ray=view-(s.fabric-float3(216,216,0))*nestDepthScale.x;
        float2 through=s.fabric.xy+ray.xy*((wall-s.fabric.z)/ray.z);
        float facing=roundWindow?-view.z:view.z;
        // In perspective a grazing camera may see the inner faces of
        // both walls. Fade only as its eye crosses the aperture plane.
        float grazing=smoothstep(0,.025,facing+214*nestDepthScale.x);
        float open=smoothstep(-.18,.04,facing+.23*(1-nestDepthScale.z));
        clip(through.y-421+425*open);
        float2 local=through-(roundWindow?float2(216,151):float2(238,166.5));
        float r=roundWindow?78:(local.y<0?74:8);
        float2 d=abs(local)-(roundWindow?float2(78,78):float2(76,103.5))+r;
        float inset=r-length(max(d,0))-min(max(d.x,d.y),0);
        clip(inset-.15);
        // Far geometry never casts into the room shadow map or receives
        // shadows from the indoor props. Its lighting belongs to the sky.
        if(s.finish==9){
            float opacity=saturate(s.tint.a)*grazing;
            clip(opacity-.001);
            // Only solid silhouettes catch the warm light at grazing
            // incidence. Keep the air, trails and translucent rain untouched.
            float3 tint=s.tint.rgb;
            if(s.tint.a>.93){
                float3 n=s.n*rsqrt(max(dot(s.n,s.n),1.e-6));
                float3 eye=normalize(ray*float3(1,-1,1));
                float3 sun=normalize(float3(-.46,.72,roundWindow?-.54:.54));
                float rim=1-saturate(abs(dot(n,eye)));
                float salience=.27+.73*saturate(.56+.56*dot(sun,n));
                float sheen=pow(saturate(dot(n,normalize(eye+sun))),20);
                tint+=smoothstep(.93,1,s.tint.a)*(1-tint)*(
                    float3(.25,.17,.16)*rim*rim*salience+float3(.075,.061,.046)*sheen);
            }
            return float4(tint*opacity,opacity);
        }
    }
    if(s.finish==9){
        float3 c=s.tint.rgb;
        [branch] if(nestLens.w>0&&s.tint.a>.97)
            c*=1-float3(.18,.19,.15)*nestShade(s.fabric,.4);
        return float4(c*s.tint.a,s.tint.a);
    }
    float3 n=normalize(s.n);
    float3 sun=normalize(nestSun);
    float l=dot(n,sun);
    float3 worldNormal=n;
    n=nestViewNormal(n);
    float rim=pow(1-saturate(n.z),3);
    float soft=smoothstep(-.70,1.08,l);
    float key=saturate(dot(n,normalize(float3(-.19,.42,1))));
    float3 base=s.tint.rgb;
    float a=saturate(s.tint.a);
    clip(a-.001);
    float3 c=base*lerp(float3(.50,.45,.54),float3(1.04,1.01,.98),soft);
    c+=.085*pow(key,8)+.049*rim;
    if(s.finish==1){ // chalk-white, warm crown and a cool underside
        c=base*lerp(float3(.624,.675,.762),float3(1.005,1.001,.995),smoothstep(-.55,.99,l));
        c+=.026*rim+float3(.041,.032,.013)*saturate(-n.y);
    } else if(s.finish==2){
        c+=.16*pow(key,13)+.052*rim;
    } else if(s.finish==3){
        float edge=pow(1-saturate(n.z),.72);
        float shine=pow(key,36);
        float reflected=pow(saturate(dot(n,normalize(float3(.54,-.67,.5)))),18);
        float3 film=lerp(float3(.99,.63,.68),base,smoothstep(-.89,.2,n.y));
        c=lerp(film,float3(1,1,.995),.1+.54*rim)+shine+.68*reflected;
        a*=saturate(.16+.74*edge+.91*shine+.61*reflected);
    } else if(s.finish==4){
        c=base*(.68+.42*soft)+.23*pow(key,5)+.025*rim;
    } else if(s.finish==5){
        c=base*(.37+.8*soft)+float3(.12,.116,.143)*pow(key,13)+.032*rim;
    } else if(s.finish==6){
        c+=.32*pow(key,26)+.11*rim;
    } else if(s.finish==7){
        c=(lerp(float3(76,98,8),float3(149,177,19),soft)
          +float3(47,45,74)*pow(key,11)+float3(9,10,8)*rim)/255;
    } else if(s.finish==8) {
        // Broad cotton shading and a brushed nap. Filter out the short
        // strands once their spacing falls below a desktop pixel.
        float roll=smoothstep(-.86,1.02,l);
        float fluff=pow(1-saturate(n.z),2.15);
        float2 uv=s.fabric.xy+float2(.32,-.22)*s.fabric.z;
        float2 strands=uv*float2(2.75,1.14);
        float clarity=1-smoothstep(1.7,3.1,length(fwidth(strands)));
        float nap=sin(strands.x+1.1*cos(uv.y+.55*uv.x))
                  *cos(strands.y+1.6*sin(1.5*uv.x-.48*uv.y));
        c=base*lerp(float3(.61,.56,.68),float3(1.037,1.003,.992),roll);
        c+=float3(1,.85,.86)*(.027*key+.103*fluff+.021*nap*clarity);
    }
    if(s.finish!=3&&s.finish!=4&&s.finish!=5){
        float shadow,ground=0;
        [branch] if(nestLens.w>0){
            // Finish 10 is DoorPanel. The arch relief and brass knob still
            // cast from their real meshes, including in the room view.
            [branch] if(s.finish==10) shadow=doorShade(s.fabric,worldNormal,l);
            else {
                shadow=nestShade(s.fabric,l);
                if(nestDoor.w>0) shadow*=smoothstep(.02,.40,l);
            }
            // Warm indirect light from the timber floor lifts the inner wall.
            float side=nestDoor.w>0 ? 0 : smoothstep(189,201,abs(s.fabric.x-216));
            // A soft fill from the open face keeps the back joinery readable.
            c+=base*float3(.29,.265,.24)*saturate(-nestLens.x)*saturate(n.z)*saturate(-l*1.6);
            c+=base*float3(.18,.145,.105)*side*saturate(-l*1.65);
        }else{
            float3 q=float3((s.fabric.xy-film.zw)*float2(stage.w,1),s.fabric.z);
            shadow=shadeAt(q,.55+contact.z*(1-saturate(l)));
            ground=contact.x>0?1-smoothstep(0,5,contact.x-s.fabric.y):0;
        }
        float3 bounce=float3(.08,.04,.028)*saturate(-n.y)*(1-shadow);
        c=c*(1-float3(.245,.265,.215)*shadow)*(1-.19*ground)+base*bounce;
    }
    return float4(saturate(c)*a,a);
}
