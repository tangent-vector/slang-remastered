// TEST:SIMPLE(filecheck=CHECK_SPV): -entry vertexMain -stage vertex -target spirv

struct Inner1
{
    var position : float4;
    var inner : Inner2*;
}

struct Inner2
{
    var position : float4;
}

struct Vertex
{
    var position : float4;
    var inner : Inner1*;
}

struct VSOutput
{
    [SystemValue("Position")] var position : float4;
}

struct PushConstants
{
    var a : float;
    var verts : Vertex*;
}

[vk.push_constant]
param pushConstants : PushConstants;

param constantBuffer : ConstantBuffer<PushConstants>;

// CHECK_SPV: OpEntryPoint
// CHECK_SPV: OpTypePointer PhysicalStorageBuffer
// CHECK_SPV: OpPtrAccessChain

// CHECK_SPV_VIA_GLSL: Glslang
// CHECK_SPV_VIA_GLSL: OpEntryPoint
// CHECK_SPV_VIA_GLSL: OpTypePointer PhysicalStorageBuffer

[shader("vertex")]
entry_point vertexMain([SystemValue("VulkanVertexID")] vertexIndex : int, result : out VSOutput)
{
    //
    // Test field access chains.
    //

    // CHECK_GLSL: (((((pushConstants_0.verts_0 + gl_VertexIndex)._data.inner_1) + 1)._data.inner_0) + 5)._data.position_0
    let position1 = pushConstants.verts[vertexIndex].inner[1].inner[5].position;

    // CHECK_GLSL: (((((constantBuffer_0.verts_0 + 7)._data.inner_1) + 3)._data.inner_0) + 4)._data.position_0
    let position2 = constantBuffer.verts[7].inner[3].inner[4].position;

    // CHECK_GLSL: (((constantBuffer_0.verts_0 + gl_VertexIndex)._data.inner_1) + 12)._data.position_1
    let position3 = constantBuffer.verts[vertexIndex].inner[12].position;

    //
    // Test accesing from a variable.
    //

    // CHECK_GLSL: ((((pushConstants_0.verts_0 + 8)._data.inner_1 + 6)._data.inner_0))._data.position_0
    let vertex = pushConstants.verts[8];
    let position4 = vertex.inner[6].inner.position;

    var output : VSOutput;
    output.position = position1 + position2 + position3 + position4;
    output.position *= pushConstants.a;

    { result = output; return; }
}

