//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

param texture : RasterizerOrderedTexture2D<float4>;

//
// Tests that an interlock region place at a non-entry point function will properly apply the SPIRV execution mode
// to the entry point function and not the child function.
//

// CHECK: OpEntryPoint
// CHECK: OpExecutionMode %main PixelInterlockOrderedEXT

func foo(coords : float4) -> float4
{
    var result : float4;

    beginInvocationInterlock();
    {
        result = texture[uint2(coords.xy)];
        texture[uint2(coords.xy)] = result + coords;
    }
    endInvocationInterlock();

    return result;
}

[shader("fragment")]
entry_point main(coords : float4, [SystemValue("Target")] result : out float4)
{
    { result = foo(coords); return; }
}
