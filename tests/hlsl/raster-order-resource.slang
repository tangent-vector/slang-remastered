//TEST:SIMPLE(filecheck=SPIRV): -target spirv -fvk-use-entrypoint-name

// METAL-DAG: {{.*}}{{\[\[}}raster_order_group(0){{\]\]}} {{\[\[}}buffer(0)
// METAL-DAG: {{.*}}{{\[\[}}raster_order_group(0){{\]\]}} {{\[\[}}texture(0)
// METAL-DAG: {{.*}}{{\[\[}}raster_order_group(0){{\]\]}} {{\[\[}}buffer(1)


param buffer : RasterizerOrderedByteAddressBuffer;

[shader("fragment")]
entry_point fragMain([SystemValue("Target")] result : out float4)
{
    // SPIRV: %fragMain{{.*}} = OpFunction
    // SPIRV: OpBeginInvocationInterlockEXT
    // SPIRV: OpEndInvocationInterlockEXT

    buffer.Store(0, 0x12345678);
    { result = float4(1, 0, 0, 1); return; }
}

param tex : RasterizerOrderedTexture2D;

[shader("fragment")]
entry_point fragMain2([SystemValue("Target")] result : out float4)
{
    // SPIRV: %fragMain2{{.*}} = OpFunction
    // SPIRV: OpBeginInvocationInterlockEXT
    // SPIRV: OpEndInvocationInterlockEXT

    tex[uint2(0, 0)] = float4(1, 0, 0, 1);
    { result = float4(1, 0, 0, 1); return; }
}

param buffer2 : RasterizerOrderedStructuredBuffer<float>;

[shader("fragment")]
entry_point fragMain3([SystemValue("Target")] result : out float4)
{
    // SPIRV: %fragMain3{{.*}} = OpFunction
    // SPIRV: OpBeginInvocationInterlockEXT
    // SPIRV: OpEndInvocationInterlockEXT

    buffer2[0] = 1;
    { result = float4(1, 0, 0, 1); return; }
}

