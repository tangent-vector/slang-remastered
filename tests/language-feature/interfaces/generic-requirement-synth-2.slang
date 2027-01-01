// Test that we allow type conformances whose base interface is generic.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IStack<let D : int>
{
    func popN<let N : int>() -> IStack<D - N>;

    func get() -> int;
}
struct StackImpl<let D : int> : IStack<D>
{
    // member 'popN' does not match interface requirement.
    func popN<let N : int>() -> StackImpl<D - N> { return StackImpl<D - N>(); }

    func get() -> int { return D; }
}

func helper<let n : int, T : IStack<n>>(stack : T) -> int
{
    return stack.popN<2>().get();
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var obj : StackImpl<5> = StackImpl<5>();

    // CHECK: 3
    outputBuffer[0] = helper(obj);
}