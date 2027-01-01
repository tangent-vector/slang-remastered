
//TEST:SIMPLE(filecheck=WGSLSPIRV1): -target spirv -stage vertex -entry vertexMain1
//TEST:SIMPLE(filecheck=WGSLSPIRV2): -target spirv -stage vertex -entry vertexMain2

//METAL1-DAG: attribute(0)
//METAL1-DAG: attribute(1)
//METAL1-NOT: attribute(2)

//METAL2-DAG: attribute(0)
//METAL2-DAG: attribute(1)
//METAL2-DAG: attribute(2)
//METAL2-NOT: attribute(3)

//WGSLSPIRV1: %vertexMain1 = OpFunction %void None
//WGSL1-DAG: @location(0) position
//WGSL1-DAG: @location(1) color
//WGSL1-NOT: @location(2)

//WGSLSPIRV2: %vertexMain2 = OpFunction %void None
//WGSL2-DAG: @location(0) uv
//WGSL2-DAG: @location(1) position
//WGSL2-DAG: @location(2) color
//WGSL2-NOT: @location(3)

struct SharedStruct
{
    var position : float4;
    var color : float4;
}

struct VertexStageInput
{
	var assembledVertex : SharedStruct;
}

[shader("vertex")]
entry_point vertexMain1(vertex : VertexStageInput, result : out float4)
{
	{ result = vertex.assembledVertex.position; return; }
}

struct sharedStructWrapper
{
    var uv : float2;
    var sharedData : SharedStruct;
}
struct VertexStageInput2
{
	var assembledVertex : sharedStructWrapper;
}

[shader("vertex")]
entry_point vertexMain2(vertex : VertexStageInput2, result : out float4)
{
	{ result = vertex.assembledVertex.sharedData.position; return; }
}
