//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Note: spirv_by_reference is only supported for passing opaque types, so this test won't produce
// expected result on vulkan.

[__NonCopyableType]
struct MyType
{
    var x : float;
    init() { x = 1.0; }
}

func myFunc1(y : float) -> MyType
{
    __return_val = MyType();
    __return_val.x += y;
}

func myFunc0(x : float) -> MyType
{
    return myFunc1(x + 1.0);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    let f = myFunc0(2.0);
    // CHECK: 4.0
    // GLSL: main(
    // GLSL-NOT: MyType {{.*}} =
    outputBuffer[0] = f.x;
}
