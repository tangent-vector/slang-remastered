// constant-fold.slang

//TEST:COMPARE_COMPUTE(targets=all):

struct AnotherStruct<let SomeValue : int>
{
    init()
    {
        value = SomeValue;
    }
    var value : int;
}

struct SomeStruct<let SomeValue : bool>
{
    init()
    {
        value = SomeValue;
    }
    var value : bool;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : SomeStruct<true>;
    var b : SomeStruct<false>;
    var c : SomeStruct<bool(1)>;
    var d : SomeStruct<bool(0)>;

    var e : AnotherStruct<true>;
    var f : AnotherStruct<false>;
    var g : AnotherStruct<2>;
    var h : AnotherStruct<-2>;


    var tid : uint = dispatchThreadID.x;

    var outVal : int;
    switch (tid)
    {
        default:
        case 0: outVal = a.value; break;
        case 1: outVal = b.value; break;
        case 2: outVal = c.value; break;
        case 3: outVal = d.value; break;
        case 4: outVal = e.value; break;
        case 5: outVal = f.value; break;
        case 6: outVal = g.value; break;
        case 7: outVal = h.value; break;
    }

    outputBuffer[tid] = outVal;
}
