// TEST:REFLECTION(filecheck=CHECK):-target spirv -stage vertex -entry vertexMain

// Test that DescriptorHandle<T> as a varying input is correctly reflected
// on non-bindless targets (SPIRV/HLSL/GLSL/WGSL)
//
// Type should be DescriptorHandle
// Layout should match uint2 (occupies 1 varying location)

// Verify that the DescriptorHandle occupies location 3
// CHECK: "name": "texture_handle"
// CHECK: "kind": "struct"
// CHECK: "name": "DescriptorHandle"
// CHECK: "kind": "varyingInput"
// CHECK: "index": 3

// Verify that the followingData occupies location 4
// CHECK: "name": "followingData"
// CHECK: "kind": "varyingInput"
// CHECK: "index": 4

struct Vertex
{
    var position : float3;
    var normal : float3;
    var uv : float2;
    var texture_handle : Texture2D.Handle;
    var followingData : uint2;
}

[shader("vertex")]
entry_point vertexMain(vertex : Vertex, [SystemValue("Position")] entryPointResult : out float4)
{
    var result : float4 = float4(vertex.position, 1.0);
    result.xyz += vertex.normal * 0.1;
    result.xy += vertex.uv * 0.1;
    var handle : uint2 = uint2(vertex.texture_handle);
    result.x += float(handle.x + vertex.followingData.x) * 0.0001;
    { entryPointResult = result; return; }
}
