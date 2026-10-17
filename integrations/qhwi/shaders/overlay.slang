cbuffer Screen : register(b0) { float2 scale; float2 translate; };
Texture2D<float4> fontAtlas : register(t0);
SamplerState fontSampler : register(s0);
struct Input { float2 position:POSITION; float2 uv:TEXCOORD0; float4 color:COLOR0; };
struct Output { float4 position:SV_Position; float2 uv:TEXCOORD0; float4 color:COLOR0; };
[shader("vertex")]
Output vertexMain(Input input) {
    Output output;
    output.position=float4(input.position*scale+translate,0,1);
    output.uv=input.uv; output.color=input.color; return output;
}
[shader("fragment")]
float4 fragmentMain(Output input):SV_Target0 { return input.color*fontAtlas.Sample(fontSampler,input.uv); }
