// assoctype-nested.slang

// Confirm that an associated type can be correctly looked up.

//TEST:COMPARE_COMPUTE(targets=all):

interface IBoneWeightSet
{
    associatedtype PackedType;
}

struct StandardBoneWeightSet : IBoneWeightSet
{
    struct PackedType
    {
        var boneIds : uint;
        var boneWeights : uint;
    }
    var field : PackedType;
}

interface IVertexFormat
{
    associatedtype BoneWeightSet : IBoneWeightSet;
}

struct VertexFormat<TBoneWeightSet : IBoneWeightSet> : IVertexFormat
{
    typealias BoneWeightSet = TBoneWeightSet;
    var weightSet : TBoneWeightSet.PackedType;
}

struct OutputType
{
    var field : VertexFormat<StandardBoneWeightSet>.BoneWeightSet.PackedType;
}

func test(val : int) -> int
{
    var rs : OutputType;
    rs.field.boneIds = 256;
    return int(rs.field.boneIds);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inputVal : int = int(tid);
    var outputVal : int = test(inputVal);
    gOutputBuffer[tid] = outputVal;
}
