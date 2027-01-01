//TEST:SIMPLE(filecheck=WGSLSPIRV): -target spirv -stage vertex -entry vertexMain

//METAL-DAG: position
//METALLIB: @vertexMain

//WGSL: @builtin(position)
//WGSLSPIRV: %vertexMain = OpFunction

// Vertex Shader

[shader("vertex")]
entry_point vertexMain(result : out float4)
{
    { result = float4(1,1,1,1); return; }
}
