//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct test2
{
    var v : uint32_t;
    [mutating]
    func DoStuff() { v = 1337; }
}

struct test
{
    static @Strand var a : test2;
    static func DoStuff() { a.DoStuff(); }
}

[shader("compute")]
entry_point computeMain()
{
    test.DoStuff();
    outputBuffer[0] = int(test.a.v);

    // CHECK: type: int32_t
    // CHECK-NEXT: 1337
}
