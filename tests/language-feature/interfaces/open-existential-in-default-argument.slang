// A default argument value can open an existential, which needs a temporary for the
// interface-typed value. The temporary is local to the default-value expression, which is
// evaluated at each call site that omits the argument.

//TEST:COMPARE_COMPUTE(filecheck-buffer=BUF, targets=vk):-output-using-type

interface IFoo
{
    func f() -> int;
}

struct FooImpl : IFoo
{
    var v : int;
    func f() -> int { return v + 1; }
}

func makeFoo(v : int) -> IFoo
{
    var r : FooImpl;
    r.v = v;
    return r;
}

func withDefault(p : int = makeFoo(10).f()) -> int
{
    return p;
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // BUF: 11
    outputBuffer[0] = withDefault();
    // BUF-NEXT: 7
    outputBuffer[1] = withDefault(7);
    // BUF-NEXT: 22
    outputBuffer[2] = withDefault() + withDefault();
}
