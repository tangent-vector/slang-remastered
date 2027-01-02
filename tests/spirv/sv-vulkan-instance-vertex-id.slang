//TEST:SIMPLE(filecheck=SPIRV): -entry main -stage vertex -target spirv

struct VSInput
{
    [SystemValue("VulkanVertexID")] var vertexID : uint;
    [SystemValue("VulkanInstanceID")] var instanceID : uint;
}

struct VSOutput
{
    [SystemValue("POSITION")] var position : float4;
}

[shader("vertex")]
entry_point main(input : VSInput, result : out VSOutput)
{
    var output : VSOutput;
    output.position = float4(float(input.vertexID + input.instanceID));

    // SPIRV-DAG: BuiltIn InstanceIndex
    // SPIRV-DAG: BuiltIn VertexIndex
    // SPIRV-NOT: BuiltIn BaseInstance
    // SPIRV-NOT: BuiltIn BaseVertex

    // GLSL-NOT: GL_ARB_shader_draw_parameters
    // GLSL-DAG: gl_VertexIndex
    // GLSL-NOT: gl_BaseVertex
    // GLSL-DAG: gl_InstanceIndex
    // GLSL-NOT: gl_BaseInstance

    // METAL-DAG: vertex_id
    // METAL-DAG: instance_id

    // WGSL-DAG: vertex_index
    // WGSL-DAG: instance_index

    { result = output; return; }
}

