// Can't test -cpu due to missing data layout support on C++ target.
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

struct Foo
{
    var a : int;
    var b : float3;
}

func testGeneric<L:IBufferDataLayout>() -> uint
{
    return alignof(Foo[2], L);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // BUF: 4
    outputBuffer[0] = alignof(Foo);
    // BUF: 4
    outputBuffer[1] = alignof(Foo, ScalarDataLayout);
    // BUF: 10
    outputBuffer[2] = alignof(Foo, Std430DataLayout);
    // BUF: 4
    outputBuffer[3] = testGeneric<ScalarDataLayout>();
    // BUF: 10
    outputBuffer[4] = testGeneric<Std430DataLayout>();
    // BUF: 4
    outputBuffer[5] = testGeneric<DefaultDataLayout>();
}

