//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can use `where` clause to constrain an associatedtype.

interface IBar
{
    associatedtype TB;
    func get() -> TB;
}

interface IFoo
{
    associatedtype TA : IBar where TA.TB == int;

    func getVal() -> TA;
}

struct BarImpl : IBar
{
    typealias TB = int;
    var x : int;
    func get() -> int { return x; }
}

struct FooImpl : IFoo
{
    typealias TA = BarImpl;
    func getVal() -> TA { var a : TA; a.x = 1; return a; }
}

func helper<T : IFoo>(foo : T) -> int
{
    // foo.getVal().get() has type `T.TA.TB`,
    // because there is a type equality constraint defined on
    // `IFoo.TA` such that `IFoo::TA.TB == int`, we should be able
    // to conclude that `T.TA.TB` is `int` and the `return` here
    // should type check.
    return foo.getVal().get();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var foo : FooImpl;

    outputBuffer[0] = float(helper(foo));
    // CHECK: 1.0
}
