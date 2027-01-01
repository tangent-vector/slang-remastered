//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4,4,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] pixelIndex : int2)
{

    // We will test floats, uints, and int vectors
    // We need all comparisons < > <= >= == !=

    var x : int = pixelIndex.x;
    var y : int = pixelIndex.y;

    var uintBits : int;
    {
        var v : uint2 = uint2(uint(x), uint(y));
        var test : uint2 = uint2(1, 3);

        var bits : int = 0;
        bits |= any(v <  test)   ? 0x01 : 0;
        bits |= any(v <= test)   ? 0x02 : 0;
        bits |= any(v == test)   ? 0x04 : 0;
        bits |= any(v >  test)   ? 0x08 : 0;
        bits |= any(v >= test)   ? 0x10 : 0;
        bits |= any(v != test)   ? 0x20 : 0;
        uintBits = bits;
    }

    var intBits : int;
    {
        var v : int2 = int2(x, y);
        var test : int2 = int2(2, 0);

        var bits : int = 0;
        bits |= any(v <  test)   ? 0x01 : 0;
        bits |= any(v <= test)   ? 0x02 : 0;
        bits |= any(v == test)   ? 0x04 : 0;
        bits |= any(v >  test)   ? 0x08 : 0;
        bits |= any(v >= test)   ? 0x10 : 0;
        bits |= any(v != test)   ? 0x20 : 0;
        intBits = bits;
    }

    var floatBits : int;
    {
        var v : float2 = float2(float(x), float(y));
        var test : float2 = float2(1, 2);

        var bits : int = 0;
        bits |= any(v <  test)   ? 0x01 : 0;
        bits |= any(v <= test)   ? 0x02 : 0;
        bits |= any(v == test)   ? 0x04 : 0;
        bits |= any(v >  test)   ? 0x08 : 0;
        bits |= any(v >= test)   ? 0x10 : 0;
        bits |= any(v != test)   ? 0x20 : 0;
        floatBits = bits;
    }

    var coerceBits : int;
    {
        var v : float2 = float2(float(x), float(y));
        var test : int2 = int2(1, 2);

        var bits : int = 0;
        bits |= any(v <  test)   ? 0x01 : 0;
        bits |= any(v <= test)   ? 0x02 : 0;
        bits |= any(v == test)   ? 0x04 : 0;
        bits |= any(v >  test)   ? 0x08 : 0;
        bits |= any(v >= test)   ? 0x10 : 0;
        bits |= any(v != test)   ? 0x20 : 0;
        coerceBits = bits;
    }

    outputBuffer[pixelIndex.x + pixelIndex.y * 4] = (coerceBits << 24) | (floatBits << 16) | (intBits << 8) | (uintBits);
}
