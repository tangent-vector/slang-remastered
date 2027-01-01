//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let id : int = asint(dispatchThreadID.x);

    {
        var i4 : int4 = int4(id, id + 1, id + 2, id + 3);

        // Identity - int vector
        i4 = asint(i4);

        var u3 : uint3 = asuint(i4.xyz);
        // Identity  - uint vec
        u3 = asuint(u3);

        var i2 : int2 = asint(u3.xy);
        var u1 : uint = asuint(i2.x);

        // Identity - uint scalar
        u1 = asuint(u1);

        outputBuffer[id + 0] = int(u1);
    }

    {
        var v : uint = asuint(id);
        var u4 : uint4 = uint4(v, v + 1, v + 2, v + 3);
        var i3 : int3 = asint(u4.xyz);
        var u2 : uint2 = asuint(i3.xy);
        var i1 : int = asint(u2.x);

        // Identity - int scalar
        i1 = asint(i1);

        outputBuffer[id + 4] = i1;
    }

    {
        // Make i4 holds id as floats so we know they are valid float values and not denormals
        var i4 : int4 = int4(asint(float(id)), asint(float(id + 1)), asint(float(id + 2)), asint(float(id + 3)));
        var f4 : float4 = asfloat(asfloat(i4));

        // Identity - float vector
        f4 = asfloat(f4);

        var u3 : uint3 = asuint(f4.xyz);
        var f2 : float2 = asfloat(u3.xy);
        var u1 : uint = asuint(f2.x);

        var f1 : float = asfloat(asfloat(u1));

        // Identity - float scalar
        f1 = asfloat(f1);

        var i1 : int = asint(f1);

        var f1_ : float = asfloat(i1);
        var i1_ : int = asint(f1_);

        outputBuffer[id + 8] = int(asfloat(i1_));
    }
}
