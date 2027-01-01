//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that a generic interface method can have a body providing default implementation.

interface IFoo
{
    func getVal() -> int;
    func getGreaterVal<let x : int>() -> int
    {
        return getVal() + x;
    }
}

struct Impl : IFoo
{
    func getVal() -> int
    {
        return 42;
    }

    // Using the default implementation for getGreaterVal.
}

func test<T:IFoo>(v : T) -> int { return v.getGreaterVal<1>(); }

//TEST_INPUT: set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var impl : Impl = Impl();
    var result : int = test(impl);
    resultBuffer[0] = result;
    // CHECK: 43
}