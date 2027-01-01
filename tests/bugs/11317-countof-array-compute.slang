// `countof(array)` is resolved by target-shared AST->IR lowering and IR
// specialization, so it must fold to the element count on every target, not
// just the interpreter; this exercises the CPU backend. (shader-slang/slang#11317)

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a5 : int[5];
    var d5 : double[5];
    var h5 : uint16_t[5];
    var v3 : int2[3];

    outputBuffer[0] = countof(a5);
    outputBuffer[1] = countof(d5);
    outputBuffer[2] = countof(h5);
    outputBuffer[3] = countof(v3);

    // CHECK: 5
    // CHECK: 5
    // CHECK: 5
    // CHECK: 3
}
