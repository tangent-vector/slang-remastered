//TEST:SIMPLE(filecheck=CHECK_SPIRV): -entry main -stage vertex -target spirv
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X4502: invalid vs_5_1 input semantic 'SV_StartVertexLocation'

param scales : StructuredBuffer<float>;

struct VSInput
{
    [SystemValue("VertexID")] var vertexID : uint;
    [SystemValue("InstanceID")] var instanceID : uint;
}

struct VSOutput
{
    [SystemValue("POSITION")] var position : float4;
}

[shader("vertex")]
entry_point main(input : VSInput,
              [SystemValue("StartVertexLocation")] startVertexLocation : uint,
              [SystemValue("StartInstanceLocation")] startInstanceLocation : uint,
              [SystemValue("ViewID")] viewIndex : uint, result : out VSOutput)
{
    var output : VSOutput;

    var x : float = float((input.vertexID + startVertexLocation)) * 0.1f;
    var y : float = float((input.instanceID + startInstanceLocation)) * 0.2f;
    output.position = float4(x, y, 0.0f, 1.0f) * scales[viewIndex];

    // CHECK_SPIRV: BuiltIn BaseVertex
    // CHECK_GLSL: gl_BaseVertex
    // CHECK_HLSL: SV_StartVertexLocation
    // CHECK_METAL: base_vertex

    // CHECK_SPIRV: BuiltIn InstanceIndex
    // CHECK_GLSL: gl_BaseInstance
    // CHECK_HLSL: SV_StartInstanceLocation
    // CHECK_METAL: base_instance

    // CHECK_SPIRV: BuiltIn ViewIndex
    // CHECK_GLSL: gl_ViewIndex
    // CHECK_HLSL: SV_ViewID
    // CHECK_METAL: amplification_id

    { result = output; return; }
}

