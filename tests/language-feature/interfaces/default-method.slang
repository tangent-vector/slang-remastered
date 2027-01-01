//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that interface method can have a body providing default implementation.

interface IFoo
{
    func getVal() -> int;
    func getGreaterVal() -> int
    {
        return getVal() + 1;
    }
    static func getStaticVal() -> int
    {
        return 100;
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

func test<T:IFoo>(v : T) -> int { return v.getGreaterVal(); }

func test2<T:IFoo>() -> int { return T.getStaticVal();}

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

    resultBuffer[1] = test2<Impl>();
    // CHECK: 100
}