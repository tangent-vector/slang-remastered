//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):

struct Foo
{
    var a : int;
}

extension Foo
{
    init(a : int)
    {
        this.a = a + 5;
    }
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // it will prefer the explicit constructor defined in the extension instead of the synthesized one in the struct
    var foo : Foo = Foo(1.0f);
    //CHECK: BUFFER: 6
    outputBuffer[0] = foo.a;
}
