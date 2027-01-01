//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

struct MyStruct: IDifferentiable
{
    var a : float;
    var b : int;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dp = diffPair(MyStruct(0.0, 0), MyStruct.Differential(0.0));

        outputBuffer[0] = dp.d.a;

        var dp2 = diffPair<MyStruct>(MyStruct(0.0, 0), MyStruct.Differential(1.0f));

        outputBuffer[1] = dp2.d.a;
    }
}
