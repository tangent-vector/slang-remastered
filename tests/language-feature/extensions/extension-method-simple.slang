// interface-extension.slang

// Test that an `extension` applied to an interface type works as users expect

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

struct MyType
{
    var v : int;
}

extension MyType
{
    func foo() -> int
    {
        return v;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var t : MyType;
    t.v = 1;
    // CHECK: 1
    outputBuffer[dispatchThreadID.x] = t.foo();
}
