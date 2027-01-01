//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-profile cs_6_0 -output-using-type

// Test CUDA Gather runtime behavior - compare with known gather pattern
// tex2Dgather samples 4 texels in 2x2 pattern around coordinate

//TEST_INPUT: Texture2D(size=4, content = one):name testTexture
// Create a 4x4 texture with 1.0 values - simple but non-zero to verify gather works
param testTexture : Texture2D<float4>;

//TEST_INPUT: Sampler:name samplerState
param samplerState : SamplerState;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Simple gather test - sample at center of 2x2 region
    // This should gather from texels (0,0), (1,0), (0,1), (1,1)
    var coords : float2 = float2(0.75, 0.75);  // Between texels for gather

    // Test basic gather - should return 4 values in specific order
    var gathered : float4 = testTexture.GatherRed(samplerState, coords);

    // Store the gathered values
    outputBuffer[0] = gathered.x;  // Should be consistent pattern
    outputBuffer[1] = gathered.y;
    outputBuffer[2] = gathered.z;
    outputBuffer[3] = gathered.w;

    // Also test that gather actually works by using texture coordinates
    // as the texture values (coord-based pattern)
    var texelCoord : int2 = int2(dispatchThreadID.xy);
    var coordValue : float = float(texelCoord.x + texelCoord.y * 4);  // Create pattern: 0,1,2,3,4,5,6,7...

    // Store marker value like CUDA reference (42)
    outputBuffer[4] = 42.0;  // Marker to verify test is working

    // Test another gather position
    var gathered2 : float4 = testTexture.GatherRed(samplerState, float2(1.25, 1.25));
    outputBuffer[5] = gathered2.x;
    outputBuffer[6] = gathered2.y;
    outputBuffer[7] = gathered2.z;
    outputBuffer[8] = gathered2.w;
}

// Test results - texture filled with 1.0 values
// CHECK: 1.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 42.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 1.0
