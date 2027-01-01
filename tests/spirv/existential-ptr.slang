//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo
{
    func getVal() -> int;
}

struct Foo : IFoo
{
    var val : int;
    func getVal() -> int { return val; }
}

struct Bar : IFoo
{
    var val : float;
    func getVal() -> int { return int(val) + 1; }
}

//TEST_INPUT: set pFoo = ubuffer(data=[0 0 2 0 2.0f], stride=4);
//TEST_INPUT: type_conformance Foo:IFoo = 1;
//TEST_INPUT: type_conformance Bar:IFoo = 2;
param pFoo : IFoo*;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 3.0
    outputBuffer[0] = pFoo->getVal();
}