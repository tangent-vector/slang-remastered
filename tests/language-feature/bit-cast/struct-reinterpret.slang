// struct-bit-cast-2.slang
// Test bit casts for read across boundaries of scalar types.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Test that bit_cast works for bit-reinterpreting one struct type as another.

struct Foo
{
    var a : uint16_t;
    var b : uint16_t;
    var c : uint32_t;
}

struct Bar
{
    var d : uint64_t;
}


//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var b : Bar = Bar(0x1122334455667788);
    var f : Foo = reinterpret<Foo>(b);
    // CHECK: 7788
    outputBuffer[0] = f.a;
    // CHECK: 5566
    outputBuffer[1] = f.b;
    // CHECK: 11223344
    outputBuffer[2] = int(f.c);

    var v : uint8_t4 = uint8_t4(0x10, 0x20, 0x30, 0x40);
    var u : uint32_t = reinterpret<uint32_t>(v);

    // CHECK: 40302010
    outputBuffer[3] = int(u);
    var ptr : int* = reinterpret<int*>(b.d);
    var f1 : Foo = reinterpret<Foo>(ptr);
    // CHECK: 11223344
    outputBuffer[4] = int(f1.c);
}
