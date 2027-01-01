// Empty (marker) interface with no methods. Verifies the existential
// layout machinery works even when there are no methods to dispatch.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

interface IMarker
{
}

struct A : IMarker
{
    var x : int;
}

struct B : IMarker
{
    var y : float;
}

func acceptMarker(m : IMarker)
{
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var m : IMarker;
    m = A(1);
    acceptMarker(m);
    m = B(2.0);
    acceptMarker(m);
    outputBuffer[0] = 42; // CHECK: 42
}
