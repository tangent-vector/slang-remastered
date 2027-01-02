//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -profile cs_6_2 -render-features half

// Test for doing a calculation using half

//TEST_INPUT:ubuffer(data=[0.2 10.0 12.0 16.0], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct Values
{
    init(index : int)
    {
        m_index = index;
    }

    [mutating] func next() -> half
    {
        var v : float = float(inputBuffer[m_index & 3]);
        m_index++;
        return half(v);
    }

    var m_index : int = 0;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var values : Values = Values(int(tid));

    var r : int = 0;

    var s0 : half = values.next();
    var s1 : half = values.next();

    if (s0 < s1)
    {
        r += 0x1;
    }

    var h2_0 : half2 = half2(values.next(), values.next());
    var h2_1 : half2 = half2(values.next(), values.next());

    if (any(h2_0 < h2_1))
    {
        r += 0x2;
    }

    if (all(h2_0 < h2_1))
    {
        r += 0x4;
    }

    var h3_0 : half3 = half3(values.next(), values.next(), values.next());
    var h3_1 : half3 = half3(values.next(), values.next(), values.next());

    if (any(h3_0 > h3_1))
    {
        r += 0x8;
    }

    if (all(h3_0 <= h3_1))
    {
        r += 0x10;
    }

    var h4_0 : half4 = half4(values.next(), values.next(), values.next(), values.next());
    var h4_1 : half4 = half4(values.next(), values.next(), values.next(), values.next());


    if (any(h4_0 > h4_1))
    {
        r += 0x8;
    }

    if (all(h4_0 <= h4_1))
    {
        r += 0x10;
    }

    if (any(!(h4_0 == h4_1)))
    {
        r += 0x20;
    }

    if (all(h4_0 != h4_1))
    {
        r += 0x40;
    }

    outputBuffer[tid] = float(r);
}
