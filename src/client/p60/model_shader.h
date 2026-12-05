#pragma once
namespace model_renderer {
inline constexpr char materialShader[]=R"(
cbuffer Camera:register(b0){column_major float4x4 viewProjection;};
cbuffer Material:register(b1){float4 uvTransform;float4 materialColor;float4 materialSurface;float4 materialFlags;};
cbuffer WorldVisibility:register(b2){float4 visibility;};
Texture2D<float> worldDepth:register(t4);
Texture2D<uint> worldIdentity:register(t5);
Texture2D baseColor:register(t0);Texture2D normalMap:register(t1);Texture2D metallicMap:register(t2);Texture2D occlusionMap:register(t3);SamplerState materialSampler:register(s0);
struct Input{float3 position:POSITION;float3 normal:NORMAL;float4 tangent:TANGENT;float2 uv:TEXCOORD0;float2 uv2:TEXCOORD1;float4 vertexColor:COLOR0;float4 offset:POSITION1;float4 rotation:TEXCOORD2;float4 color:COLOR1;float4 surface:TEXCOORD3;};
struct Output{float4 clip:SV_POSITION;float3 local:TEXCOORD0;float3 normal:TEXCOORD1;float4 tangent:TEXCOORD2;float2 uv:TEXCOORD3;float2 uv2:TEXCOORD4;float4 vertexColor:COLOR0;nointerpolation float4 color:COLOR1;nointerpolation float4 surface:TEXCOORD5;};
float3 rotate(float4 q,float3 v){float3 t=2*cross(q.xyz,v);return v+q.w*t+cross(q.xyz,t);}
Output VSMain(Input i){Output o;o.local=i.position;o.normal=rotate(i.rotation,i.normal);o.tangent=float4(rotate(i.rotation,i.tangent.xyz),i.tangent.w);float3 p=rotate(i.rotation,i.position)+i.offset.xyz;o.clip=mul(viewProjection,float4(p,1));o.clip.z=(o.clip.z+o.clip.w)*.5;o.color=i.color;o.surface=i.surface;o.uv=i.uv;o.uv2=i.uv2;o.vertexColor=i.vertexColor;return o;}
float3 linearToSRGB(float3 c){return lerp(c*12.92,1.055*pow(max(c,0),1/2.4)-.055,step(.0031308,c));}
uint PSDepth(Output i):SV_TARGET0{if(materialFlags.x>=0)clip(baseColor.Sample(materialSampler,i.uv*uvTransform.xy+uvTransform.zw).a*materialColor.a-materialFlags.x);return (uint)i.surface.z;}
struct Fragment{float4 color:SV_TARGET0;float4 focus:SV_TARGET1;};
Fragment PSMain(Output i){
 if(visibility.z>0){
  int3 p=int3(int2(i.clip.xy),0);
  // A placed-piece marker is attached to that observation's current mesh and
  // pose. Its own nearest surface must not reject itself on a float-depth tie.
  // Other real pieces still use the strict depth test, even millimetres away.
  bool ownSurface=visibility.z>1&&i.surface.z>0&&worldIdentity.Load(p)==(uint)i.surface.z;
  if(!ownSurface)clip(worldDepth.Load(p)-i.clip.z+visibility.w);
 }
 float2 uv=i.uv*uvTransform.xy+uvTransform.zw;
 float4 albedo=baseColor.Sample(materialSampler,uv)*materialColor;
 if(materialFlags.x>=0)clip(albedo.a-materialFlags.x);
 albedo.rgb*=lerp(1,i.vertexColor.rgb,materialFlags.z);
 float3 n=normalize(i.normal);float3 tangent=i.tangent.xyz-n*dot(n,i.tangent.xyz);
 tangent=normalize(tangent);float3 bitangent=cross(n,tangent)*i.tangent.w;
 // Unity's RG-or-AG normal packing supports the original BC7 / DXT5 maps.
 float4 packed=normalMap.Sample(materialSampler,uv);float2 xy=float2(packed.r*packed.a,packed.g)*2-1;xy*=materialSurface.x;
 float3 mapped=float3(xy,sqrt(saturate(1-dot(xy,xy))));n=normalize(tangent*mapped.x+bitangent*mapped.y+n*mapped.z);
 float4 metal=metallicMap.Sample(materialSampler,uv);
 float metallic=metal.r*materialSurface.y;float smoothness=metal.a*materialSurface.z;
 float ao=occlusionMap.Sample(materialSampler,materialFlags.y>.5?i.uv2:uv).g;
 ao=lerp(1,ao,materialSurface.w);
 float3 light=normalize(float3(.45,.82,.35));float diffuse=.55+.45*saturate(dot(n,light));
 // Neutral preview illumination keeps the authored albedo visible on both sides.
 // Game weather, scene reflections and post-processing are deliberately external.
 float sheen=pow(saturate(dot(n,normalize(float3(.3,.9,.4)))),lerp(8,80,smoothness))*.12;
 float3 c=albedo.rgb*diffuse*lerp(.65,1,ao)+lerp(.04,albedo.rgb,metallic)*sheen;
 c=linearToSRGB(c);
 // Status remains a thin band and a small tint over the original texture.
 float stripe=abs(frac((i.local.y-.08)/1.5+.5)-.5);float aa=max(fwidth(i.local.y)/1.5,.001);
 float band=(1-smoothstep(.025-aa,.025+aa,stripe))*i.surface.x;
 c=lerp(c,i.color.rgb,i.surface.x*.08);c=lerp(c,i.color.rgb,band*.90);
 // The active construction target is a guide even with photographic textures.
 c=lerp(c,float3(.24,1,.24),i.surface.y*.52);
 Fragment o;o.color=float4(saturate(c),i.color.a);o.focus=float4(i.surface.y,i.clip.z,i.surface.z,0);return o;
}
)";
inline constexpr char outlineShader[]=R"(
Texture2D<float4> scene:register(t0);Texture2D<float4> selected:register(t1);
Texture2D<float> worldDepth:register(t4);cbuffer WorldVisibility:register(b2){float4 visibility;};
Texture2D<uint> worldIdentity:register(t5);
bool visibleEdge(float4 marker,int2 p,float realDepth){
 return visibility.z==0||(visibility.z>1&&marker.z>0&&worldIdentity.Load(int3(p,0))==(uint)marker.z)||marker.y<realDepth+visibility.w;
}
float4 VSMain(uint id:SV_VertexID):SV_POSITION{return float4(id==2?3:-1,id==1?3:-1,0,1);}
float4 PSMain(float4 position:SV_POSITION):SV_TARGET{
 int2 p=int2(position.xy);float4 base=scene.Load(int3(p,0));
 if(selected.Load(int3(p,0)).x>.5)return base;
 uint width,height;selected.GetDimensions(width,height);int2 limit=int2(width,height)-1;
 float nearEdge=0,farEdge=0;
 [unroll]for(int y=-1;y<=1;++y)[unroll]for(int x=-1;x<=1;++x){
  float4 a=selected.Load(int3(clamp(p+int2(x,y)*2,0,limit),0));
  float4 b=selected.Load(int3(clamp(p+int2(x,y)*4,0,limit),0));
  float realDepth=visibility.z>0?worldDepth.Load(int3(p,0)):1;
  nearEdge=max(nearEdge,a.x*visibleEdge(a,p,realDepth));
  farEdge=max(farEdge,b.x*visibleEdge(b,p,realDepth));
 }
 if(nearEdge>.5)return float4(.35,1,.35,1);
 if(farEdge>.5)return float4(.025,.08,.025,.96);
 return base;
}
)";
}
