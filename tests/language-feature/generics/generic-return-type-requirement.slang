//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// HLSL-NOT: AnyValue

interface IStack<let D : int>
{
    func popN<let N : int>() -> IStack<D - N>;

    func get() -> int;
}
struct StackImpl<let D : int> : IStack<D>
{
    // We should be able to specialize the callsites of this function to use
    // the concrete type instead of resorting to dynamic dispatch.
    func popN<let N : int>() -> IStack<D - N> { return StackImpl<D-N>(); }

    func get() -> int { return D; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func test<let D : int, S : IStack<D>>(stack : S) -> int
{
    return stack.popN<2>().get();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var stack : StackImpl<5>;

    // CHECK: 2
    outputBuffer[0] = test(stack);
}
