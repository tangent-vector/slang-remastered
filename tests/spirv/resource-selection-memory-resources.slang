//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O0
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type -Xslang -O3
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -O0 -validate-ir
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -O3

// Check that per-invocation selections between two different storage buffers, byte-address
// buffers and constant buffers read, write and update the chosen resource, and that the module
// needs no variable pointers. Each invocation picks the first resource when its index is even.

// SPIRV-NOT: VariablePointers
// SPIRV: OpEntryPoint
// GLSL: void main()

//TEST_INPUT: ubuffer(data=[10 11 12 13], stride=4):name inputA
param inputA : StructuredBuffer<uint>;
//TEST_INPUT: ubuffer(data=[20 21 22 23 24 25], stride=4):name inputB
param inputB : StructuredBuffer<uint>;
//TEST_INPUT: ubuffer(data=[0 0 0 0 0], stride=4):name scratchA
param scratchA : RWStructuredBuffer<uint>;
//TEST_INPUT: ubuffer(data=[0 0 0 0 0], stride=4):name scratchB
param scratchB : RWStructuredBuffer<uint>;
//TEST_INPUT: ubuffer(data=[0], stride=4):name countA
param countA : RWByteAddressBuffer;
//TEST_INPUT: ubuffer(data=[0], stride=4):name countB
param countB : RWByteAddressBuffer;

struct Constants
{
    var value : uint;
}
//TEST_INPUT: cbuffer(data=[7 0 0 0]):name constantsA
param constantsA : ConstantBuffer<Constants>;
//TEST_INPUT: cbuffer(data=[9 0 0 0]):name constantsB
param constantsB : ConstantBuffer<Constants>;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name results
param results : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    var i : uint = threadID.x;
    var chooseA : bool = (i & 1) == 0;

    var input : StructuredBuffer<uint> = chooseA ? inputA : inputB;
    var scratch : RWStructuredBuffer<uint> = chooseA ? scratchA : scratchB;
    var count : RWByteAddressBuffer = chooseA ? countA : countB;
    var constants : ConstantBuffer<Constants> = chooseA ? constantsA : constantsB;

    results[i] = input[i];
    var elementCount : uint; var stride : uint;
    input.GetDimensions(elementCount, stride);
    results[12 + i] = elementCount;
    results[16 + i] = constants.value;

    scratch[i] = 100 + i;
    InterlockedAdd(scratch[4], i + 1);
    var previous : uint;
    count.InterlockedAdd(0, i + 1, previous);

    AllMemoryBarrierWithGroupSync();

    // Scaling one buffer by 1000 shows which buffer each invocation wrote.
    results[4 + i] = scratchA[i] + 1000 * scratchB[i];
    if (i == 0)
    {
        results[8] = scratchA[4];
        results[9] = scratchB[4];
        results[10] = countA.Load(0);
        results[11] = countB.Load(0);
    }
}

// Reads through the selected StructuredBuffer.
// CHECK: 10
// CHECK-NEXT: 21
// CHECK-NEXT: 12
// CHECK-NEXT: 23
// Writes through the selected RWStructuredBuffer.
// CHECK-NEXT: 100
// CHECK-NEXT: 101000
// CHECK-NEXT: 102
// CHECK-NEXT: 103000
// Atomic adds through the selected RWStructuredBuffer and RWByteAddressBuffer.
// CHECK-NEXT: 4
// CHECK-NEXT: 6
// CHECK-NEXT: 4
// CHECK-NEXT: 6
// GetDimensions of the selected StructuredBuffer.
// CHECK-NEXT: 4
// CHECK-NEXT: 6
// CHECK-NEXT: 4
// CHECK-NEXT: 6
// Field reads through the selected ConstantBuffer.
// CHECK-NEXT: 7
// CHECK-NEXT: 9
// CHECK-NEXT: 7
// CHECK-NEXT: 9
