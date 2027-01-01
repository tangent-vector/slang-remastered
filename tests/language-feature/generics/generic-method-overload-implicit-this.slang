// Regression test for https://github.com/shader-slang/slang/issues/9678
//
// When a generic method overload calls another generic method overload on the
// same struct (using implicit `this`), the compiler must include `this` in the
// IR call arguments. Previously this triggered an assert in constexpr
// propagation because the callee function type expected the `this` parameter
// but the call omitted it.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct Foo
{
    var x : int;

    func load<T>(handle : int) -> int
    {
        return load<T>(handle, 0);
    }

    func load<T>(handle : int, offset : int) -> int
    {
        return x + handle + offset;
    }
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var foo : Foo;
    foo.x = 100;
    // CHECK: 105
    outputBuffer[0] = foo.load<float>(5);
}
