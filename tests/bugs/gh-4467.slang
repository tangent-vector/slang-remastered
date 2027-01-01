//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK): -output-using-type


// Test that we can synthesize a [mutating] interface requirement from a nonmutating implementation,
// and the interface requirement signature contains an output interface-typed parameter.

//TEST_INPUT: ubuffer(data=[0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func getVal() -> int;
}

interface IBar
{
    [mutating] func method(o : out IFoo);
}

struct FooImpl : IFoo
{
    var x : int;
    func getVal() -> int { return x; }
}

struct BarImpl : IBar
{
    func method(o : out IFoo)
    {
        o = FooImpl(1);
    }
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var bar : BarImpl;
    var foo : IFoo;
    bar.method(foo);
    // CHK: 1
    outputBuffer[0] = foo.getVal();
}