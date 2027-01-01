//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-entry computeMain -output-using-type

import glsl;

//TEST_INPUT: ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func Test_unpackUnorm4x8() -> bool
{
    var val : vector<float,4>;
    val[0] = 1.0f / 1.0f;
    val[1] = 1.0f / 2.0f;
    val[2] = 1.0f / 4.0f;
    val[3] = 1.0f / 8.0f;

    let packed : uint32_t = packUnorm4x8(val);
    let unpacked : vector<float,4> = unpackUnorm4x8(packed);

    return true
        && int(unpacked[0] * 1.0f) == 1
        && int(unpacked[1] * 2.0f) == 1
        && int(unpacked[2] * 4.0f) == 1
        && int(unpacked[3] * 8.0f) == 1
        ;
}

func Test_unpackSnorm4x8() -> bool
{
    var val : vector<float,4>;
    val[0] = 1.0f / 1.0f;
    val[1] = 1.0f / 2.0f;
    val[2] = 1.0f / 4.0f;
    val[3] = 1.0f / 8.0f;

    let packed : uint32_t = packSnorm4x8(val);
    let unpacked : vector<float,4> = unpackSnorm4x8(packed);

    return true
        && int(unpacked[0] * 1.0f) == 1
        && int(unpacked[1] * 2.0f) == 1
        && int(unpacked[2] * 4.0f) == 1
        && int(unpacked[3] * 8.0f) == 1
        ;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    //BUF:1
    outputBuffer[0] = int(true
        && Test_unpackUnorm4x8()
        && Test_unpackSnorm4x8()
        );
}
