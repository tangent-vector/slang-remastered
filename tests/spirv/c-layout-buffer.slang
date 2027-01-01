//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):
//TEST:SIMPLE(filecheck=SPIRV): -stage compute -entry computeMain -target spirv -fvk-use-c-layout
struct A
{
    var f0 : uint64_t;
    var f1 : uint32_t;
    // Padding of 4 bytes must exist in CPU layout, but not in scalar layout.
}

struct B
{
    var f : float3;
}

struct C // Total size should be 40 bytes.
{
    var a : A;            // 16 bytes, alignment 8
    var test1 : uint32_t; // 4 bytes, alignment 4
    var b : B;            // 12 bytes, alignment 4
    var test2 : uint32_t; // 4 bytes, alignment 4
    var c : bool; // 1 bytes, alignment 1
    var d : bool; // 1 bytes, alignment 1
}

//TEST_INPUT:set cpuBuffer = ubuffer(data=[1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20], stride=4)
param cpuBuffer : StructuredBuffer<C, CDataLayout>;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // The CPU layout should be the same as ScalarDataLayout, except that the
    // size of structs is rounded up to their alignment.

    // CHECK: 5
    // CHECK: 9
    // CHECK: F
    // CHECK: 13
    outputBuffer[0] = cpuBuffer[0].test1;
    outputBuffer[1] = cpuBuffer[0].test2;
    outputBuffer[2] = cpuBuffer[1].test1;
    outputBuffer[3] = cpuBuffer[1].test2;
}

// SPIRV: OpMemberDecorate %A_c 0 Offset 0
// SPIRV: OpMemberDecorate %A_c 1 Offset 8
// SPIRV: OpMemberDecorate %B_c 0 Offset 0
// SPIRV: OpMemberDecorate %C_c 0 Offset 0
// SPIRV: OpMemberDecorate %C_c 1 Offset 16
// SPIRV: OpMemberDecorate %C_c 2 Offset 20
// SPIRV: OpMemberDecorate %C_c 3 Offset 32
// SPIRV: OpMemberDecorate %C_c 4 Offset 36
// SPIRV: OpMemberDecorate %C_c 5 Offset 37
// SPIRV: OpDecorate %_runtimearr_C_c ArrayStride 40

