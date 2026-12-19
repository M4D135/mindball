// BITUME macOS 0.2.14 · Piste.metal, composition sur textures prémultipliées.
#include <metal_stdlib>
using namespace metal;

constant float2 coin[6]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
constexpr sampler bord(address::clamp_to_edge,filter::linear,mip_filter::linear);
inline float carre(float x){return x*x;}
inline float puissance4(float x){return carre(carre(x));}
inline float puissance5(float x){return puissance4(x)*x;}
inline float puissance8(float x){return carre(puissance4(x));}
struct Glyph {float4 pos [[position]];float2 uv;};
vertex Glyph tableau(uint id [[vertex_id]],constant float4& cadre [[buffer(0)]]){
    float2 uv=coin[id%6];
    return {float4((cadre.xy+uv*cadre.zw)*float2(2,-2)+float2(-1,1),0,1),uv};
}
fragment half4 pixel(Glyph f [[stage_in]],texture2d<half> image [[texture(0)]]){
    return image.sample(bord,f.uv);
}

