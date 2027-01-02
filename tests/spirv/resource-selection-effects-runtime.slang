//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O0
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O1
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -validate-ir -validate-ir-detailed

// We write through a selected image and read both images afterward. Each invocation writes
// a different texel, so the unselected image must still contain its initial zero value.
// Executing both writes speculatively would fail the comparison even if the selected image
// received the correct value.
// We run the write/read comparisons at both `-O0` and `-O1`.
// SPIRV: OpImageWrite
// GLSL: imageStore
//TEST_INPUT: RWTexture2D(format=R32Uint, size=4, content=zero):name textureA
param textureA : RWTexture2D<uint>;
//TEST_INPUT: RWTexture2D(format=R32Uint, size=4, content=zero):name textureB
param textureB : RWTexture2D<uint>;
//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    var chooseA : bool = (threadID.x & 1) == 0;
    var coordinate : uint2 = uint2(threadID.x, 0);
    var value : uint = threadID.x + 1;
    var selected : RWTexture2D<uint> = select(chooseA, textureA, textureB);
    selected[coordinate] = value;
    AllMemoryBarrier();

    var expectedA : uint = chooseA ? value : 0;
    var expectedB : uint = chooseA ? 0 : value;
    var correctA : bool = textureA[coordinate] == expectedA;
    var correctB : bool = textureB[coordinate] == expectedB;
    outputBuffer[threadID.x] = uint(correctA && correctB ? 1 : 0);
}

// CHECK: type: uint32_t
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
