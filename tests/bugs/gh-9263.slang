//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile spirv_1_6 -O3 -entry computeMain

// Test for issue #9263: Internal Compiler Error on ConstantBuffer<matrix> access

[vk.binding(0, 0)] param tex_out : RWTexture2D<float4>;
[vk.binding(1, 0)] param mat_camera : ConstantBuffer<float4x4>;

[shader("compute")]
[numthreads(8, 8, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] thread_i : uint3) {
    var vec : float4;

    // Test vector subscript
    vec = mat_camera[3];

    // Test scalar subscript
    vec.x = mat_camera[3][0];

    // Test member access
    vec.x = mat_camera._41;

    // Test copy to standalone float4x4 before access
    var mat_copy : float4x4 = mat_camera;
    vec = mat_copy[3];
    vec.x = mat_copy[3][0];
    vec.x = mat_copy._41;

    // Writing output so it doesn't get optimized away
    tex_out[thread_i.xy] = vec;
}

// CHECK: OpCapability
