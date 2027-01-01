// this-in-extension.slang

// Test that an `This` type works correctly when there is an extension.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

interface IFoo
{
    static @Compile let identity : This;
}

extension<T:IFoo> T
{
    func getIdentity() -> This
    {
        return identity;
    }
}

struct FooImpl : IFoo
{
    var v : int = 1;
    static @Compile let identity : This = This();
}


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var foo : FooImpl = FooImpl();
    var ident = foo.getIdentity();
    // CHECK: 1
    outputBuffer[0] = ident.v;
}
