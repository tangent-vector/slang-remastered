// Check that texture fields that are never written in either arm of a branch do not become
// resource selections. Each arm builds its own struct, so each unwritten field reaches the merge
// as two distinct undefined values. The merged field is undefined on every path, so resource
// selection must not dispatch on it: a call that takes the structs runs once when the written
// fields agree, and once per written texture when they differ, rather than once per combination
// of the unwritten fields.

//TEST:SIMPLE(filecheck=SAME):-target spirv -entry sameTexture -stage compute -validate-ir
//TEST:SIMPLE(filecheck=SAME):-target spirv -entry sameTexture -stage compute -validate-ir -O0
//TEST:SIMPLE(filecheck=CHOSEN):-target spirv -entry chosenTexture -stage compute -validate-ir
//TEST:SIMPLE(filecheck=CHOSEN):-target spirv -entry chosenTexture -stage compute -validate-ir -O0
//TEST:SIMPLE(filecheck=SAME_COMBINED):-target spirv -entry sameCombined -stage compute -validate-ir
//TEST:SIMPLE(filecheck=SAME_COMBINED):-target spirv -entry sameCombined -stage compute -validate-ir -O0
//TEST:SIMPLE(filecheck=CHOSEN_COMBINED):-target spirv -entry chosenCombined -stage compute -validate-ir
//TEST:SIMPLE(filecheck=CHOSEN_COMBINED):-target spirv -entry chosenCombined -stage compute -validate-ir -O0

param textureA : Texture2D<float4>;
param textureB : Texture2D<float4>;
param samplerState : SamplerState;
param outputBuffer : RWStructuredBuffer<float4>;

// Only one of the texture fields is written, and `kind` says which.
struct AnyTexture
{
    var texture4 : Texture2D<float4>;
    var texture1 : Texture2D<float>;
    var texture2 : Texture2D<float2>;
    var kind : int;
}

func makeAnyTexture(texture : Texture2D<float4>) -> AnyTexture
{
    var result : AnyTexture;
    result.texture4 = texture;
    result.kind = 4;
    return result;
}

func sampleAnyTexture(t : AnyTexture, uv : float2) -> float4
{
    if (t.kind == 1)
        return t.texture1.SampleLevel(samplerState, uv, 0).xxxx;
    if (t.kind == 2)
        return t.texture2.SampleLevel(samplerState, uv, 0).xyxy;
    return t.texture4.SampleLevel(samplerState, uv, 0);
}

[noinline]
func sampleBoth(first : AnyTexture, second : AnyTexture, uv : float2) -> float4
{
    return sampleAnyTexture(first, uv) + sampleAnyTexture(second, uv);
}

// Both arms write the same textures, so no choice remains and the call is not duplicated.
//
// SAME: %sameTexture = OpFunction
// SAME-COUNT-1: OpFunctionCall
// SAME-NOT: OpFunctionCall
// SAME: OpFunctionEnd
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point sameTexture([SystemValue("DispatchThreadID")] id : uint3)
{
    var first : AnyTexture;
    var second : AnyTexture;
    if (id.x != 0)
    {
        first = makeAnyTexture(textureA);
        second = makeAnyTexture(textureB);
    }
    else
    {
        first = makeAnyTexture(textureA);
        second = makeAnyTexture(textureB);
    }
    outputBuffer[0] = sampleBoth(first, second, float2(id.xy));
}

// The arms write different textures to both structs, but under the same condition. The written
// fields are chosen together, so the call runs in one of two arms. Both calls are in the entry
// point: its end may not come before the second one.
//
// CHOSEN: %chosenTexture = OpFunction
// CHOSEN: OpFunctionCall
// CHOSEN-NOT: OpFunctionEnd
// CHOSEN: OpFunctionCall
// CHOSEN-NOT: OpFunctionCall
// CHOSEN: OpFunctionEnd
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point chosenTexture([SystemValue("DispatchThreadID")] id : uint3)
{
    var first : AnyTexture;
    var second : AnyTexture;
    if (id.x != 0)
    {
        first = makeAnyTexture(textureA);
        second = makeAnyTexture(textureB);
    }
    else
    {
        first = makeAnyTexture(textureB);
        second = makeAnyTexture(textureA);
    }
    outputBuffer[0] = sampleBoth(first, second, float2(id.xy));
}

// The same choices with combined texture-samplers. An unwritten combined field holds an unwritten
// texture and an unwritten sampler, and neither may become a choice to dispatch on.
param combinedA : Sampler2D<float4>;
param combinedB : Sampler2D<float4>;

struct AnyCombined
{
    var combined4 : Sampler2D<float4>;
    var combined1 : Sampler2D<float>;
    var combined2 : Sampler2D<float2>;
    var kind : int;
}

func makeAnyCombined(combined : Sampler2D<float4>) -> AnyCombined
{
    var result : AnyCombined;
    result.combined4 = combined;
    result.kind = 4;
    return result;
}

func sampleAnyCombined(t : AnyCombined, uv : float2) -> float4
{
    if (t.kind == 1)
        return t.combined1.SampleLevel(uv, 0).xxxx;
    if (t.kind == 2)
        return t.combined2.SampleLevel(uv, 0).xyxy;
    return t.combined4.SampleLevel(uv, 0);
}

[noinline]
func sampleBothCombined(first : AnyCombined, second : AnyCombined, uv : float2) -> float4
{
    return sampleAnyCombined(first, uv) + sampleAnyCombined(second, uv);
}

// SAME_COMBINED: %sameCombined = OpFunction
// SAME_COMBINED-COUNT-1: OpFunctionCall
// SAME_COMBINED-NOT: OpFunctionCall
// SAME_COMBINED: OpFunctionEnd
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point sameCombined([SystemValue("DispatchThreadID")] id : uint3)
{
    var first : AnyCombined;
    var second : AnyCombined;
    if (id.x != 0)
    {
        first = makeAnyCombined(combinedA);
        second = makeAnyCombined(combinedB);
    }
    else
    {
        first = makeAnyCombined(combinedA);
        second = makeAnyCombined(combinedB);
    }
    outputBuffer[0] = sampleBothCombined(first, second, float2(id.xy));
}

// CHOSEN_COMBINED: %chosenCombined = OpFunction
// CHOSEN_COMBINED: OpFunctionCall
// CHOSEN_COMBINED-NOT: OpFunctionEnd
// CHOSEN_COMBINED: OpFunctionCall
// CHOSEN_COMBINED-NOT: OpFunctionCall
// CHOSEN_COMBINED: OpFunctionEnd
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point chosenCombined([SystemValue("DispatchThreadID")] id : uint3)
{
    var first : AnyCombined;
    var second : AnyCombined;
    if (id.x != 0)
    {
        first = makeAnyCombined(combinedA);
        second = makeAnyCombined(combinedB);
    }
    else
    {
        first = makeAnyCombined(combinedB);
        second = makeAnyCombined(combinedA);
    }
    outputBuffer[0] = sampleBothCombined(first, second, float2(id.xy));
}
