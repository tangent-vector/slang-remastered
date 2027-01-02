//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O0
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O1
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -O0 -validate-ir -validate-ir-detailed

// Each iteration either rotates four textures or rotates the first three in the opposite
// direction. Repeated steps can reach all 24 orders. The four loop-carried variables each
// keep their own integer selector because their next values depend on earlier iterations.
// SPIRV-DAG: %first = OpPhi %uint
// SPIRV-DAG: %second = OpPhi %uint
// SPIRV-DAG: %third = OpPhi %uint
// SPIRV-DAG: %fourth = OpPhi %uint
//
// Each invocation applies three steps chosen by the bits of its index, tracks the same
// permutation with ordinary integers, and compares five samples with references that select no
// resource: one per variable, and one call that takes two of them. The last output checks that
// the fixture distinguishes the four textures on the test device.

//TEST_INPUT: Texture2D(size=4, content=gradient, format=RGBA8Unorm):name smallTexture
param smallTexture : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=8, content=gradient, format=RGBA8Unorm):name largeTexture
param largeTexture : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=4, content=one):name whiteTexture
param whiteTexture : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=4, content=zero):name blackTexture
param blackTexture : Texture2D<float4>;
//TEST_INPUT: Sampler(filteringMode=point):name pointSampler
param pointSampler : SamplerState;
//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

@Compile let kCoordinate : float2 = float2(0.4, 0.6);

// The reference result for a texture named by an ordinary index: no resource is selected here.
func sampleReference(index : uint) -> float4
{
    switch (index)
    {
    case 0:
        return smallTexture.SampleLevel(pointSampler, kCoordinate, 0);
    case 1:
        return largeTexture.SampleLevel(pointSampler, kCoordinate, 0);
    case 2:
        return whiteTexture.SampleLevel(pointSampler, kCoordinate, 0);
    default:
        return blackTexture.SampleLevel(pointSampler, kCoordinate, 0);
    }
}

func sampleTwo(earlier : Texture2D<float4>, later : Texture2D<float4>) -> float4
{
    return earlier.SampleLevel(pointSampler, kCoordinate, 0) +
           2 * later.SampleLevel(pointSampler, kCoordinate, 0);
}

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    var first : Texture2D<float4> = smallTexture;
    var second : Texture2D<float4> = largeTexture;
    var third : Texture2D<float4> = whiteTexture;
    var fourth : Texture2D<float4> = blackTexture;
    var firstIndex : uint = 0;
    var secondIndex : uint = 1;
    var thirdIndex : uint = 2;
    var fourthIndex : uint = 3;
    for (var turn : uint = 0; turn < 3; turn++)
    {
        var previousFirst : Texture2D<float4> = first;
        var previousSecond : Texture2D<float4> = second;
        var previousFirstIndex : uint = firstIndex;
        var previousSecondIndex : uint = secondIndex;
        if (((threadID.x >> turn) & 1) != 0)
        {
            first = second;
            second = third;
            third = fourth;
            fourth = previousFirst;
            firstIndex = secondIndex;
            secondIndex = thirdIndex;
            thirdIndex = fourthIndex;
            fourthIndex = previousFirstIndex;
        }
        else
        {
            first = third;
            second = previousFirst;
            third = previousSecond;
            firstIndex = thirdIndex;
            secondIndex = previousFirstIndex;
            thirdIndex = previousSecondIndex;
        }
    }

    var passedChecks : uint = 0;
    passedChecks += all(first.SampleLevel(pointSampler, kCoordinate, 0) ==
                        sampleReference(firstIndex))
                        ? 1
                        : 0;
    passedChecks += all(second.SampleLevel(pointSampler, kCoordinate, 0) ==
                        sampleReference(secondIndex))
                        ? 1
                        : 0;
    passedChecks += all(third.SampleLevel(pointSampler, kCoordinate, 0) ==
                        sampleReference(thirdIndex))
                        ? 1
                        : 0;
    passedChecks += all(fourth.SampleLevel(pointSampler, kCoordinate, 0) ==
                        sampleReference(fourthIndex))
                        ? 1
                        : 0;
    var expectedTwo : float4 = sampleReference(firstIndex) + 2 * sampleReference(thirdIndex);
    passedChecks += uint(all(sampleTwo(first, third) == expectedTwo) ? 1 : 0);
    outputBuffer[threadID.x] = passedChecks;

    // Only one invocation writes the fixture check, which compares every pair of textures.
    if (threadID.x == 0)
    {
        var distinctPairs : uint = 0;
        for (var earlier : uint = 0; earlier < 4; earlier++)
            for (var later : uint = earlier + 1; later < 4; later++)
                distinctPairs += uint(any(sampleReference(earlier) != sampleReference(later)) ? 1 : 0);
        outputBuffer[8] = uint(distinctPairs == 6 ? 1 : 0);
    }
}

// CHECK: type: uint32_t
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 5
// CHECK-NEXT: 1
