//TEST:SIMPLE: -target spirv -entry main -stage fragment -g -validate-ir -verify-debug-serial-ir -o 13074-static-resource-entry-point-resource-parameter.hlsl

// Entry-point legalization moves a resource parameter to module scope and records its originating
// entry point with `IREntryPointParamDecoration`. That decoration is metadata, not another way to
// invoke `main`, so it must not prevent resource-global legalization.

@Strand var cachedTexture : Texture2D<float4>;

[shader("fragment")]
entry_point main(inputTexture : Texture2D<float4>, [SystemValue("Target")] result : out float4)
{
    cachedTexture = inputTexture;
    { result = cachedTexture.Load(int3(0, 0, 0)); return; }
}

//CHECK-LABEL: float4 main()
//CHECK: .Load
