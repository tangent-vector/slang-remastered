//TEST:SIMPLE(filecheck=CHECK_SPV): -target spirv -entry vertexMain -stage vertex

struct S1
{
    [vk.offset(32)]
    var a : float2;

    var b : float3;

    [vk.offset(16)]
    var c : float4;
  }

[vk.push_constant]
param pc : S1;

struct VertexOutput
{
    [SystemValue("Position")] var position : float4;
}

// CHECK_SPV: OpDecorate [[STRUCT:%[a-zA-Z0-9_]+]] Block
// CHECK_SPV-NEXT: OpMemberDecorate [[STRUCT]] 0 Offset 32
// CHECK_SPV-NEXT: OpMemberDecorate [[STRUCT]] 1 Offset 48
// CHECK_SPV-NEXT: OpMemberDecorate [[STRUCT]] 2 Offset 16

// CHECK_GLSL: layout(std430) uniform
// CHECK_GLSL-NEXT: {
// CHECK_GLSL-NEXT: layout(offset = 32) vec2 a
// CHECK_GLSL-NEXT: vec3 b
// CHECK_GLSL-NEXT: layout(offset = 16) vec4 c

[shader("vertex")]
entry_point vertexMain(result : out VertexOutput)
{
    var output : VertexOutput;
    output.position = float4(pc.a.x, pc.b.y, pc.c.z, 1.0);
    { result = output; return; }
}

