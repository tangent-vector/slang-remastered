//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IValueGeneric<let D : int> {}
struct ValGenericImpl<let D : int> : IValueGeneric<D> {}

struct NestedValueGeneric<let D : int, S : IValueGeneric<D>>
{
    var x : int;
}

func acceptor<let D : int, S : IValueGeneric<D>>(x : NestedValueGeneric<D, S>)
{
    outputBuffer[0] = D + x.x;
}
func test(x : NestedValueGeneric<2, ValGenericImpl<2>>)
{
    // Test that we can correctly infer acceptor.D and acceptor.S from `x`.
    acceptor(x);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var x : NestedValueGeneric<2, ValGenericImpl<2>>;
    x.x = 1;
    test(x);
    // CHECK: 3
}