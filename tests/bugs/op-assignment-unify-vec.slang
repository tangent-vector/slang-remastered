//TEST:COMPARE_COMPUTE(targets=all):


//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;


func silly<T : __BuiltinIntegerType, let N : int>(a : vector<T, N>, b : inout vector<T, N>)
{
    b *= a;
}

func silly2<T : __BuiltinIntegerType, let N : int>(a : vector<T, N>, b : out vector<T, N>)
{
    b = a;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v : int2 = int2(0, 0);
    var u : uint2 = uint2(0, 0);

    var idx : int = int(dispatchThreadID.x);

    var uidx : uint2 = uint2(uint(idx), uint(idx * idx));

    v += uidx;
    u += idx;

    silly(u, v);
    silly(v, u);

    // Check that detects issues with undefined variables.

    var undef1 : int2; var undef2 : int2;          // undefined
    // Downstream compilers detect this
    //silly(u, undef1);
    silly2(u, undef2);

    var added : uint2 = (u + v + undef2);

    outputBuffer[idx] = added.x + added.y;
}
