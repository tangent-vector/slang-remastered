// enum-tag-type-compare.slang

// Test comparisons for `enum`s with explicit tag types

//TEST:COMPARE_COMPUTE(targets=all):

enum MaterialType : uint32_t
{
    A,
    B,
    C,
    D,
}

struct Material
{
    func getType() -> MaterialType { return MaterialType(_type); }

    var _type : uint;
}

func test(val : uint) -> uint
{
    var m : Material = Material(val);

    var b : MaterialType = MaterialType.B;

    var result : int = 0x100000;
    if(m.getType() == b) result += 0x10;
    if(m.getType() != b) result += 0x100;
    if(uint(m.getType()) == uint(b)) result += 0x1000;
    if(uint(m.getType()) != uint(b)) result += 0x10000;

    return uint(result);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inVal : uint = tid;
    var outVal : uint = test(inVal);
    outputBuffer[tid] = outVal;
}
