//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O0
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O1
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -O0 -validate-ir -validate-ir-detailed
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -validate-ir -validate-ir-detailed -O1

// Each invocation rotates three selected textures zero through five times. We rotate their
// sampled values separately to establish the expected results without resource selections.
// Each output must pass six checks: the three initial values differ pairwise, and all three
// textures selected after the loop produce the corresponding rotated reference values.
// We run these comparisons at both `-O0` and `-O1`.
// SPIRV: OpLoopMerge
// SPIRV: OpImageSampleExplicitLod

//TEST_INPUT: Texture2D(size=4, content=one):name textureA
param textureA : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=4, content=zero):name textureB
param textureB : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=4, content=gradient):name textureC
param textureC : Texture2D<float4>;
//TEST_INPUT: Sampler(filteringMode=linear):name sampler
param sampler : SamplerState;
//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(6, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    var uv : float2 = float2(0.4, 0.6);
    var originalA : float4 = textureA.SampleLevel(sampler, uv, 0);
    var originalB : float4 = textureB.SampleLevel(sampler, uv, 0);
    var originalC : float4 = textureC.SampleLevel(sampler, uv, 0);
    var expectedA : float4 = originalA;
    var expectedB : float4 = originalB;
    var expectedC : float4 = originalC;
    var selectedA : Texture2D<float4> = textureA;
    var selectedB : Texture2D<float4> = textureB;
    var selectedC : Texture2D<float4> = textureC;

    // We save `selectedA` before changing any selected binding. Starting from
    // `(textureA, textureB, textureC)`, one iteration produces `(textureB, textureC, textureA)`.
    // Zero, one, and two iterations distinguish every position; three through five iterations
    // also check that the state survives a complete rotation.
    for (var iteration : uint = 0; iteration < threadID.x; iteration++)
    {
        var previousA : Texture2D<float4> = selectedA;
        selectedA = selectedB;
        selectedB = selectedC;
        selectedC = previousA;

        var previousExpectedA : float4 = expectedA;
        expectedA = expectedB;
        expectedB = expectedC;
        expectedC = previousExpectedA;
    }

    // A total of six requires every comparison to pass. The initial pairwise comparisons
    // prevent indistinguishable texture contents from hiding an incorrect permutation.
    var passedChecks : uint = 0;
    passedChecks += uint(any(originalA != originalB) ? 1 : 0);
    passedChecks += uint(any(originalA != originalC) ? 1 : 0);
    passedChecks += uint(any(originalB != originalC) ? 1 : 0);
    passedChecks += uint(all(selectedA.SampleLevel(sampler, uv, 0) == expectedA) ? 1 : 0);
    passedChecks += uint(all(selectedB.SampleLevel(sampler, uv, 0) == expectedB) ? 1 : 0);
    passedChecks += uint(all(selectedC.SampleLevel(sampler, uv, 0) == expectedC) ? 1 : 0);
    outputBuffer[threadID.x] = passedChecks;
}

// CHECK: type: uint32_t
// CHECK-NEXT: 6
// CHECK-NEXT: 6
// CHECK-NEXT: 6
// CHECK-NEXT: 6
// CHECK-NEXT: 6
// CHECK-NEXT: 6
