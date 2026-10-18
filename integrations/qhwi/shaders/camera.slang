// Four root-constant vectors (64 bytes), updated once per frame.
cbuffer Camera : register(b0) {
    float4 cameraPositionAndAspect;
    float4 cameraRight;
    float4 cameraUp;
    float4 cameraForward;
};
float3 ToView(float3 value) {
    return float3(dot(value,cameraRight.xyz), dot(value,cameraUp.xyz), dot(value,cameraForward.xyz));
}
float4 ProjectView(float3 view) {
    const float nearPlane=cameraRight.w>0?cameraRight.w:0.005, farPlane=cameraForward.w>nearPlane?cameraForward.w:20.0;
    return float4(view.x/(0.75*cameraPositionAndAspect.w), view.y/0.75,
                  farPlane/(farPlane-nearPlane)*(view.z-nearPlane), view.z);
}
