
//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer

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
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = asint(dispatchThreadID.x);

    var size : int = 0;
    switch (idx)
    {
        case 0:     size = sizeof(Enum); break;
        case 1:     size = sizeof(EnumTypeDef); break;
        case 2:     size = sizeof(EnumTypeAlias); break;
        case 3:     size = sizeof(idx); break;
        case 4:     size = sizeof(Enum.A); break;
        case 5:     size = sizeof(Enum.B); break;
        case 6:     size = sizeof(Enum8.A); break;
        case 7:     size = sizeof(Enum8.B); break;
        default: break;
    }

    outputBuffer[idx] = size;
}
