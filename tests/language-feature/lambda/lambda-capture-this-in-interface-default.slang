// Regression test for https://github.com/shader-slang/slang/issues/12923
// A lambda inside an interface default method may capture `this`: the receiver is
// registered as a closure capture, and the synthesized closure field is named so it
// does not collide with the reserved `This` name during constructor synthesis. The
// captured `this` must reach the lambda body, so `f()` returns getVal() * 2 == 42.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func getVal() -> int;
    func compute() -> int
    {
        let f = () => this.getVal() * 2;
        return f();
    }
}

struct Impl : IFoo
{
    func getVal() -> int { return 21; }
}

func test<T : IFoo>(v : T) -> int
{
    return v.compute();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var impl : Impl = Impl();
    outputBuffer[0] = test(impl);
    // CHECK: 42
}
