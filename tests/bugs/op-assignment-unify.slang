//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;


func silly<T : __BuiltinIntegerType>(a : T, b : inout T)
{
    b *= a;
}

func silly2<T : __BuiltinIntegerType>(a : T, b : out T)
{
    b = a;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v : int = 0;
    var u : uint = 0;

    var idx : int = int(dispatchThreadID.x);
    var uidx : uint = uint(idx);

    v += int(uidx);
    u += uint(idx);

    silly(u, v);
    silly(v, u);

    // Check that detects issues with undefined variables.

    var undef1 : int; var undef2 : int;          // undefined

    // Downstream compilers detect this...
    //silly(u, undef1);
    silly2(u, undef2);

    outputBuffer[idx] = u + uint(v) + uint(undef2);
}
