// Regression test for #12792: predecessor-constant switch selectors should be
// jump-threaded away. A branch cascade selects a compile-time-constant integer
// tag per path, and a later `switch` consumes it. The tag is constant along
// every incoming edge, so the second dispatch is redundant and should be
// eliminated -- leaving no `OpSwitch` in the emitted SPIR-V, matching the
// control ("fused") form that dispatches directly in each arm.

//TEST:SIMPLE(filecheck=SPLIT): -target spirv-asm -entry splitMain -stage compute -O3
//TEST:SIMPLE(filecheck=FUSED): -target spirv-asm -entry fusedMain -stage compute -O3

// The split form must no longer emit a runtime tag dispatch.
// SPLIT-NOT: OpSwitch

// The fused control form never had one.
// FUSED-NOT: OpSwitch

// CUDA/PTX is a co-equal motivating target in #12792 (the reporter measured
// +10,232 PTX bytes for the split form), so pin the same dispatch-reduction on
// the CUDA backend: the threaded split form must emit no `switch` statement,
// matching the fused control. (A non-threadable selector still emits `switch(`
// -- see the negative test's runtimeSelectorMain -- so this is not vacuous. The
// `#line` directives naming this file use `switch-`, not `switch(`, so they do
// not trip the check.) These need no GPU: the CUDA text is emitted on the host.

// CUDASPLIT-NOT: switch(

// CUDAFUSED-NOT: switch(

// Also run the threaded (split) path end to end and check it still computes the
// same values as the fused control -- so a rewrite that wires a case to the
// wrong result would fail here even though no OpSwitch survives. The -O3 variant
// runs with the threading pass active (computeMain emits no OpSwitch at -O3).
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=EQ):-output-using-type
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=EQ):-output-using-type -Xslang -O3

struct SampleResult
{
    var value : float3;
    var pdf : float;
    var tag : uint;
}

interface ILobe
{
    [ForceInline]
    func sample(wi : float3, u : float2) -> SampleResult;
}

struct Lobe<let ID : int> : ILobe
{
    var tint : float3;
    var roughness : float;

    [ForceInline]
    func sample(wi : float3, u : float2) -> SampleResult
    {
        let id : float = float(ID);
        let axis : float3 = normalize(float3(0.2 + 0.03 * id, 0.3 + 0.02 * id, 0.9 - 0.04 * id));
        let cosine : float = abs(dot(normalize(wi), axis));
        var response : float = cosine * (0.8 + 0.03 * id) + roughness * (0.02 + 0.004 * id);
        response = (response * response + u.x * 0.03125) / (1.0 + roughness * (1.0 - cosine));

        var result : SampleResult;
        result.value = tint * response * (0.75 + 0.25 * u.y);
        result.pdf = saturate(cosine * (0.5 + 0.008 * id) + roughness * 0.125);
        result.tag = uint(ID);
        return result;
    }
}

struct MaterialData
{
    var lobe0 : Lobe<0>; var selection0 : float;
    var lobe1 : Lobe<1>; var selection1 : float;
    var lobe2 : Lobe<2>; var selection2 : float;
    var lobe3 : Lobe<3>; var selection3 : float;
    var lobe4 : Lobe<4>; var selection4 : float;
    var lobe5 : Lobe<5>; var selection5 : float;
    var lobe6 : Lobe<6>; var selection6 : float;
    var lobe7 : Lobe<7>; var selection7 : float;
}

struct InputData
{
    var wi : float3;
    var selector : float;
    var u : float2;
    var materialIndex : uint;
}

[ForceInline]
func sampleConcrete<T : ILobe>(lobe : T, wi : float3, u : float2) -> SampleResult
{
    return lobe.sample(wi, u);
}

[ForceInline]
func finishSample(result : SampleResult) -> SampleResult
{
    var result : SampleResult = result;
    result.value = result.value * 0.875 + result.pdf * float3(0.01, 0.03, 0.04);
    result.pdf = saturate(dot(result.value, float3(0.25, 0.5, 0.25)) + 0.01);
    return result;
}

// Maintainable form: selection and heterogeneous dispatch are separate.
[ForceInline]
func sampleSplit(data : MaterialData, wi : float3, selector : float, u : float2) -> SampleResult
{
    let c0 : float = data.selection0;
    let c1 : float = c0 + data.selection1;
    let c2 : float = c1 + data.selection2;
    let c3 : float = c2 + data.selection3;
    let c4 : float = c3 + data.selection4;
    let c5 : float = c4 + data.selection5;
    let c6 : float = c5 + data.selection6;
    let c7 : float = c6 + data.selection7;
    let target : float = saturate(selector) * c7;

    var selected : int;
    if (target < c0) selected = 0;
    else if (target < c1) selected = 1;
    else if (target < c2) selected = 2;
    else if (target < c3) selected = 3;
    else if (target < c4) selected = 4;
    else if (target < c5) selected = 5;
    else if (target < c6) selected = 6;
    else selected = 7;

    var result : SampleResult = SampleResult();
    switch (selected)
    {
    case 0: result = sampleConcrete(data.lobe0, wi, u); break;
    case 1: result = sampleConcrete(data.lobe1, wi, u); break;
    case 2: result = sampleConcrete(data.lobe2, wi, u); break;
    case 3: result = sampleConcrete(data.lobe3, wi, u); break;
    case 4: result = sampleConcrete(data.lobe4, wi, u); break;
    case 5: result = sampleConcrete(data.lobe5, wi, u); break;
    case 6: result = sampleConcrete(data.lobe6, wi, u); break;
    case 7: result = sampleConcrete(data.lobe7, wi, u); break;
    }
    return finishSample(result);
}

// Control form: preserve the selected type until its concrete call.
[ForceInline]
func sampleFused(data : MaterialData, wi : float3, selector : float, u : float2) -> SampleResult
{
    let c0 : float = data.selection0;
    let c1 : float = c0 + data.selection1;
    let c2 : float = c1 + data.selection2;
    let c3 : float = c2 + data.selection3;
    let c4 : float = c3 + data.selection4;
    let c5 : float = c4 + data.selection5;
    let c6 : float = c5 + data.selection6;
    let c7 : float = c6 + data.selection7;
    let target : float = saturate(selector) * c7;

    var result : SampleResult;
    if (target < c0) result = sampleConcrete(data.lobe0, wi, u);
    else if (target < c1) result = sampleConcrete(data.lobe1, wi, u);
    else if (target < c2) result = sampleConcrete(data.lobe2, wi, u);
    else if (target < c3) result = sampleConcrete(data.lobe3, wi, u);
    else if (target < c4) result = sampleConcrete(data.lobe4, wi, u);
    else if (target < c5) result = sampleConcrete(data.lobe5, wi, u);
    else if (target < c6) result = sampleConcrete(data.lobe6, wi, u);
    else result = sampleConcrete(data.lobe7, wi, u);
    return finishSample(result);
}

param materials : StructuredBuffer<MaterialData>;
param inputs : StructuredBuffer<InputData>;
param results : RWStructuredBuffer<SampleResult>;

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point splitMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    let input : InputData = inputs[tid.x];
    results[tid.x] = sampleSplit(materials[input.materialIndex], input.wi, input.selector, input.u);
}

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point fusedMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    let input : InputData = inputs[tid.x];
    results[tid.x] = sampleFused(materials[input.materialIndex], input.wi, input.selector, input.u);
}

// Build a MaterialData/InputData from a scalar seed so the test needs no complex
// buffer input, then check the threaded split form agrees with the fused control
// component-by-component. Writes 1 on agreement.
func makeMaterial(s : float) -> MaterialData
{
    var d : MaterialData;
    d.lobe0.tint = float3(0.1 + s, 0.2, 0.3); d.lobe0.roughness = 0.4; d.selection0 = 0.1 + 0.05 * s;
    d.lobe1.tint = float3(0.2, 0.3 + s, 0.4); d.lobe1.roughness = 0.3; d.selection1 = 0.1;
    d.lobe2.tint = float3(0.3, 0.4, 0.5 + s); d.lobe2.roughness = 0.2; d.selection2 = 0.1;
    d.lobe3.tint = float3(0.4 + s, 0.5, 0.6); d.lobe3.roughness = 0.1; d.selection3 = 0.1;
    d.lobe4.tint = float3(0.5, 0.6 + s, 0.7); d.lobe4.roughness = 0.5; d.selection4 = 0.1;
    d.lobe5.tint = float3(0.6, 0.7, 0.8 + s); d.lobe5.roughness = 0.6; d.selection5 = 0.1;
    d.lobe6.tint = float3(0.7 + s, 0.8, 0.9); d.lobe6.roughness = 0.7; d.selection6 = 0.1;
    d.lobe7.tint = float3(0.8, 0.9 + s, 1.0); d.lobe7.roughness = 0.8; d.selection7 = 0.1;
    return d;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=eqBuffer
param eqBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Sweep the selector across all eight arms so every case is exercised; every
    // per-arm agreement flag is checked below (one ordered EQ line per arm), so a
    // rewrite that mis-wires any single case fails.
    for (var i : int = 0; i < 8; ++i)
    {
        let selector : float = (float(i) + 0.5) / 8.0;
        let data : MaterialData = makeMaterial(float(i) * 0.01);
        let wi : float3 = float3(0.3, 0.5, 0.8);
        let u : float2 = float2(0.25, 0.75);

        var a : SampleResult = sampleSplit(data, wi, selector, u);
        var b : SampleResult = sampleFused(data, wi, selector, u);

        var d : float = abs(a.value.x - b.value.x) + abs(a.value.y - b.value.y) +
                  abs(a.value.z - b.value.z) + abs(a.pdf - b.pdf) + abs(float(a.tag) - float(b.tag));
        eqBuffer[i] = (d < 1e-5) ? 1 : 0;
    }
    // EQ: 1
    // EQ: 1
    // EQ: 1
    // EQ: 1
    // EQ: 1
    // EQ: 1
    // EQ: 1
    // EQ: 1
}
