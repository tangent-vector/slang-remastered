// mutating-method-syn.slang
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
// Test ability to directly output SPIR-V

interface IFoo
{
    [mutating]
    func bar(y : inout int) -> int;
}

struct Val : IFoo
{
    var x : int;

    func bar(y : int) -> int
    {
        return x + y;
    }
}

func test<T:IFoo>(f : inout T, y : inout int) -> int
{
    return f.bar(y);
}

//TEST_INPUT:set result = out ubuffer(data=[0 0 0 0], stride=4)

param result : RWStructuredBuffer<int>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : Val;
    var y : int = 0;
    v.x = 1;

    // CHECK: 1
    result[0] = test(v, y);
}
