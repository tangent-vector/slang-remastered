//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can use `where` clause to constrain associatedtype of generic type parameters.

interface IFoo
{
    associatedtype TA;
}

struct FooImpl : IFoo
{
    typealias TA = int;
}

func process<T>(v : T) -> T.TA
    where T : IFoo
    where T.TA == int
{
    return 1;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var fooImpl : FooImpl;
    outputBuffer[0] = process(fooImpl);
    // CHECK: 1.0
}
