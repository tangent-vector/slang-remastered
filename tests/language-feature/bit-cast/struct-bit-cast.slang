// struct-bit-cast.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test that bit_cast works for bit-reinterpreting one struct type as another.

struct Foo
{
    var a : uint;
    var b : float;
    var fvec : float2;
}

struct Inner
{
    var v : int;
    var s : uint;
}

struct Bar
{
    var u : int;
    var i : Inner;
    var t : uint;
}

func test0(val : int) -> int
{
    var b : Bar;
    b.u = val;
    b.i.v = asint(2.0f);
    b.i.s = asuint(1.25);
    b.t = asuint(0.25);
    var f : Foo = bit_cast<Foo, Bar>(b);
    return int(f.a) + int(f.b) + int(float(f.fvec.x / f.fvec.y)); // val + 2 + 5
}

struct Smaller
{
    var s : int;
}

struct Larger
{
    var x : int; var y : int;
}

func test1() -> int
{
    return 1;
}


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test0(inVal) + test1();
    outputBuffer[tid] = outVal;
}
