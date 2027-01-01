// Null comparison on a pointer to interface type compiles correctly. The
// IFoo* can be initialized to nullptr and compared against nullptr for safe
// null-guarded dispatch patterns.
//
// The dispatch through p->getVal() is not tested here because SIMPLE tests
// don't load type conformances. The null branch path is the verification target.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func getVal() -> int;
}

struct Foo : IFoo
{
    var val : int;
    func getVal() -> int { return val; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var p : IFoo* = nullptr;

    // Null comparison on IFoo* must compile and execute correctly.
    if (p != nullptr)
    {
        outputBuffer[0] = 1;
    }
    else
    {
        // Null pointer: take the else branch.
        // CHECK: -1
        outputBuffer[0] = -1;
    }
}
