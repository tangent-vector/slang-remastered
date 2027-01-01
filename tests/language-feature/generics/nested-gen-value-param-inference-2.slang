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

extension<let D : int, S : IValueGeneric<D>> NestedValueGeneric<D, S>
{
    func foo()
    {
        acceptor(this);
    }
}
func test2(x : NestedValueGeneric<2, ValGenericImpl<2>>)
{
    // 'foo' should be a member of 'NestedValueGeneric<2, ValGenericImpl<2>>' through
    // the extension above.
    x.foo();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var x : NestedValueGeneric<2, ValGenericImpl<2>>;
    x.x = 1;
    test2(x);
    // CHECK: 3
}