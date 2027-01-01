//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry vertexMain -stage vertex

// This test verifies that DescriptorHandle is properly decomposed to uint2 for location assignment
// and doesn't cause overlapping location assignments.

// CHECK: OpDecorate %{{.*}}position Location 0
// CHECK: OpDecorate %{{.*}}normal Location 1  
// CHECK: OpDecorate %{{.*}}uv Location 2
// CHECK: OpDecorate %{{.*}}not_decomposed Location 3
// CHECK: OpDecorate %{{.*}}explicit_handle Location 4

struct Vertex
{
    var position : float3;
    var normal : float3; 
    var uv : float2;
    var not_decomposed : Texture2D.Handle; // Should decompose to uint2 and get location 3
    var explicit_handle : uint2; // Workaround - explicit uint2, should get location 4
}

[shader("vertex")]
entry_point vertexMain(vertex : Vertex, [SystemValue("Position")] entryPointResult : out float4)
{
    var result : float4 = float4(vertex.position, 1.0);
    result.xyz += vertex.normal * 0.1;
    result.xy += vertex.uv * 0.1;

    var handle1 : uint2 = uint2(vertex.not_decomposed);
    var handle2 : uint2 = vertex.explicit_handle;
    result.x += float(handle1.x + handle2.x) * 0.0001;

    { entryPointResult = result; return; }
}
