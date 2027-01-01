//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func returnConditionalTrue(val : int) -> Conditional<int, true>
{
    return val;
}

func returnConditionalFalse(unused : int) -> Conditional<int, false>
{
    return unused;
}

// CHECK: 42
// CHECK-NEXT: -1
// CHECK-NEXT: 10
// CHECK-NEXT: -1
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ct : Conditional<int, true> = returnConditionalTrue(42);
    if (let v = ct.get())
        outputBuffer[0] = v;
    else
        outputBuffer[0] = -1;

    var cf : Conditional<int, false> = returnConditionalFalse(99);
    if (let v = cf.get())
        outputBuffer[1] = v;
    else
        outputBuffer[1] = -1;

    var direct : Conditional<int, true> = 10;
    if (let v = direct.get())
        outputBuffer[2] = v;
    else
        outputBuffer[2] = -1;

    var empty : Conditional<int, false>;
    if (let v = empty.get())
        outputBuffer[3] = v;
    else
        outputBuffer[3] = -1;
}
