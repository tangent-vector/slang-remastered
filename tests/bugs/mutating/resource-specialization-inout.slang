// Bug related to resource specialization on unused resource typed fields.

//TEST:COMPARE_COMPUTE(targets=all):
// LLVM disabled due to missing texture support.

//TEST_INPUT: Texture2D(size=4, content = one):name t2D
param t2D : Texture2D;

struct MyType
{
    var tex : Texture2D;
    var data : int;
    [mutating]
    func f(val : int)
    {
        data += val;
    }
}

func test(val : int) -> int
{
    var t : MyType = MyType(t2D, 0);
    t.f(val);
    return t.data;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inputVal : int = tid;
    var outputVal : int = test(inputVal);
    gOutputBuffer[tid] = outputVal;
}
