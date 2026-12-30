// A room vertex has one position shared by the orbit camera and the key.
// Coordinates are logical units, x right, y down, z towards the viewer.
// Both stages have an unbound b2 (zero lens) outside the room pass.
cbuffer NestCamera : register(b2) {
    float4 nestLens;          // cos yaw, sin yaw, zoom / 216, camera=1, key=2
    float4 nestDepthScale;    // perspective, software flag, cos pitch, sin pitch
    float4 nestActor;         // centre x/y/z, half the native body height
    float4 nestDoor;          // hinge centre in world space, reciprocal focus
    float4 nestLightBox;      // shadow centre, extent, door width
};
Texture2D<float> nestDepth : register(t1);
SamplerComparisonState nestCompare : register(s1);

// Geometry uses Y down. Surface shading uses Y up.
static const float3 nestSun=float3(-.40,.65,.63);
static const float2 nestShear=float2(-nestSun.x,nestSun.y)/nestSun.z;
float2 nestLight(float3 world) {
    // Parallel rays along the same direction as the native satin shader.
    return (world.xy-nestLightBox.xy+nestShear*world.z)/nestLightBox.z;
}
float4 nestProject(float3 world) {
    if(nestLens.w>1.5)
        return float4(nestLight(world)*float2(2,-2),.5-world.z/1024,1);
    float2 xz=world.xz-float2(216,0);
    xz=xz*nestLens.x + float2(xz.y,-xz.x)*nestLens.y;
    // Pitch around local X after world yaw. This basis remains valid at
    // ninety degrees, where yaw acts as a turn of the floor plan.
    float2 yz=float2(world.y-216,xz.y);
    yz=nestDepthScale.z*yz+nestDepthScale.w*float2(yz.y,-yz.x);
    // Keep a genuine clip-space w. The rasterizer interpolates normals,
    // shadows, seam markings and depth in perspective across each triangle.
    return float4(float2(xz.x,-yz.x)*nestLens.z,.5-yz.y/1200,1-yz.y*nestDepthScale.x);
}
float3 nestViewNormal(float3 n) {
    if(nestLens.w>0){
        n.xz=n.xz*nestLens.x+float2(n.z,-n.x)*nestLens.y;
        // Material-space normals point up, opposite to room Y.
        n.yz=n.yz*nestDepthScale.z+float2(-n.z,n.y)*nestDepthScale.w;
    }
    return n;
}
float nestShade(float3 world,float incidence) {
    float2 uv=nestLight(world)+.5;
    // Hardware comparison filtering with four rotated taps. The receiver
    // bias is expressed in room units and grows at grazing angles.
    // The side panels lie nearly parallel to the incoming rays. Offset
    // the receiver enough for the entire PCF footprint to clear the panel.
    float wallBias=2.4*smoothstep(191,202,abs(world.x-216));
    float compare=.5-(world.z+.65+wallBias+1.95*(1-saturate(incidence)))/1024;
    float2 a=float2(.75,.28)/768;
    float2 b=float2(-a.y,a.x);
    float inner=1-.25*(nestDepth.SampleCmpLevelZero(nestCompare,uv+a,compare)
                      +nestDepth.SampleCmpLevelZero(nestCompare,uv-a,compare)
                      +nestDepth.SampleCmpLevelZero(nestCompare,uv+b,compare)
                      +nestDepth.SampleCmpLevelZero(nestCompare,uv-b,compare));
    // On the CPU rasterizer retain the contact filter only.
    float shadow=inner*.76;
    [branch] if(nestDepthScale.y<.5){
        // The surrounding lamp fills shadows further from the support. Broaden
        // the outer ring as the distance between blocker and receiver grows.
        float blocker=(.5-nestDepth.Load(int3(uv*768,0)))*1024-world.z;
        float spread=smoothstep(7,105,blocker);
        float radius=1+.88*spread;
        float2 u=(a+b)*radius;
        float2 v=(a-b)*radius;
        float outer=1-.25*(nestDepth.SampleCmpLevelZero(nestCompare,uv+u,compare)
                          +nestDepth.SampleCmpLevelZero(nestCompare,uv-u,compare)
                          +nestDepth.SampleCmpLevelZero(nestCompare,uv+v,compare)
                          +nestDepth.SampleCmpLevelZero(nestCompare,uv-v,compare));
        shadow=saturate(.62*inner+.38*outer)*(.91-.42*spread);
    }
    return shadow;
}
