// Authored KHR diffuse-transmission factors, plus optional homogeneous volume.
struct ThinMaterial {float4 transmission;float4 volume;float4 options;};
float3 ThinColor(ThinMaterial m) {
    float3 color=m.transmission.rgb;
    if(m.volume.w>0&&m.options.x>0)color*=pow(saturate(m.volume.rgb),m.volume.w/m.options.x);
    return color;
}
float ThinFactor(ThinMaterial m,float metallic){return saturate(m.transmission.w)*(1-saturate(metallic));}

float3 ThinDiffuse(float3 n,float3 v,float3 l,ThinMaterial m,float metallic) {
    float fresnel=.04+.96*pow(1-saturate(dot(n,v)),5);
    return ThinColor(m)*ThinFactor(m,metallic)*(1-fresnel)*saturate(-dot(n,l))/3.14159265;
}
