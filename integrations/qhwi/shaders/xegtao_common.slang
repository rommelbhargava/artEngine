// Engine glue. The included Intel files remain byte-identical to the pin.
#define XE_GTAO_USE_HALF_FLOAT_PRECISION 0
#define XE_GTAO_FP32_DEPTHS
#define XE_GTAO_GENERATE_NORMALS_INPLACE
// Vanilla engine compatibility macros referenced by the original header.
#define VA_SATURATE saturate
#define XE_GTAO_DEFAULT_THIN_OBJECT_HEURISTIC 0
#include "XeGTAO.h"
cbuffer XeConstants : register(b4) { GTAOConstants xe; }
#include "XeGTAO.hlsli"
SamplerState pointClamp : register(s0);
