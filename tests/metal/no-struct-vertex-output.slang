//TEST:SIMPLE(filecheck=WGSLSPIRV): -target spirv -stage vertex -entry vertexMain

//METAL-DAG: position
//METALLIB: @vertexMain

//WGSL: @builtin(position)
//WGSLSPIRV: %vertexMain = OpFunction

// Vertex Shader

float4 vertexMain()
{
    return float4(1,1,1,1);
}
