//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can use `where` clause to constrain the type of a type pack.

interface IFoo
{
    associatedtype TA;
}

struct FooImpl : IFoo
{
    typealias TA = int;
}

func add(a : inout int, b : int)
{
    a += b;
}

func process<each T>(v : T) -> int where T == int
{
    var result : int = 0;
    expand add(result, each v);
    return result;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    outputBuffer[0] = process(1,2,3);
    // CHECK: 6.0
}
