
//TEST:COMPARE_COMPUTE(targets=all):


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

// Check Enum without base type

enum Enum
{
    A = 10,
    B = 20,
}

enum Enum8 : uint8_t
{
    A = 20,
    B = 19,
}

// Check type aliases

typealias EnumTypeDef = Enum;
typealias EnumTypeAlias = Enum;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = asint(dispatchThreadID.x);

    var size : int = 0;
    switch (idx)
    {
        default:
        case 0:     size = alignof(Enum); break;
        case 1:     size = alignof(EnumTypeDef); break;
        case 2:     size = alignof(EnumTypeAlias); break;
        case 3:     size = alignof(idx); break;
    }

    outputBuffer[idx] = size;
}
