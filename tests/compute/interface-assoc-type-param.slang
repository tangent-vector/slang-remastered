// Tests using associated types through an existential-struct-typed param.

//TEST:COMPARE_COMPUTE(targets=all):

[anyValueSize(8)]
interface IInterface
{
    associatedtype TEval:IEval;
    func getEval() -> TEval;
}

[anyValueSize(8)]
interface IEval
{
    func eval() -> uint;
}

//TEST_INPUT: type_conformance Impl:IInterface = 0
struct Impl : IInterface
{
    var val : uint;
    struct TEval : IEval
    {
        var val : uint;
        func eval() -> uint
        {
            return val;
        }
    }
    func getEval() -> TEval
    {
        var rs : TEval;
        rs.val = val;
        return rs;
    }
}

struct Params
{
    var obj : StructuredBuffer<IInterface>;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<uint>;

func compute(tid : uint, p : Params)
{
    gOutputBuffer[tid] = p.obj[0].getEval().eval();
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3,
//TEST_INPUT:set params.obj = new StructuredBuffer<IInterface>{ new Impl{1}}
    @Uniform params : Params)
{
	var tid : uint = dispatchThreadID.x;
	compute(tid, params);
}
