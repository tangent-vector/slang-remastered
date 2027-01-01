//TEST:SIMPLE(filecheck=CHECK): -target spirv -I $dirname

//CHECK: OpEntryPoint

// shaders.slang

//
// This file provides a simple vertex and fragment shader that can be compiled
// using Slang. This code should also be valid as HLSL, and thus it does not
// use any of the new language features supported by Slang.
//

import Scene.Scene;

// Output of the vertex shader, and input to the fragment shader.
struct CoarseVertex
{
    var color : float3;
}

// Output of the fragment shader
struct Fragment
{
    var color : float4;
}


// Fragment Shader

[shader("fragment")]
entry_point main(
    coarseVertex : CoarseVertex, [SystemValue("Target")] result : out float4)
{
    var fragColor : float3 = coarseVertex.color;

    { result = float4(fragColor, 1.0); return; }
}
