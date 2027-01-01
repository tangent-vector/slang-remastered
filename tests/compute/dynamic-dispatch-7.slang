//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for associated-typed return values
// and local variables.
// TODO: test arguments of associated type.
[anyValueSize(8)]
interface IAssoc
{
    func Compute() -> int;
}
[anyValueSize(16)]
interface IInterface
{
    associatedtype TAssoc : IAssoc;

    [mutating]
    func SetVal(inVal : int);

    func GetAssoc() -> TAssoc;
}

func CreateT_Assoc_Inner<T:IInterface>(inVal : int) -> T.TAssoc
{
    var obj : T;
    obj.SetVal(inVal);
    return obj.GetAssoc();
}

func CreateT_Assoc<T:IInterface>(inVal : int) -> T.TAssoc
{
    return CreateT_Assoc_Inner<T>(inVal);
}

func CreateT<T:IInterface>(inVal : int) -> T
{
    var obj : T;
    obj.SetVal(inVal);
    return obj;
}

struct Impl : IInterface
{
    struct TAssoc : IAssoc
    {
        var base : int;
        func Compute() -> int
        {
            return base;
        }
    }

    var assoc : TAssoc;
    [mutating]
    func SetVal(inVal : int)
    {
        assoc.base = inVal;
    }

    func GetAssoc() -> TAssoc
    {
        return assoc;
    }
}

func test() -> int
{
    var obj = CreateT<Impl>(2);
    var obj2 = CreateT_Assoc<Impl>(1);
    // TODO: compiler crash if type parameter is missing.
    // (hitting lowering logic of TypeEqualityWitness)
    var obj3 = CreateT_Assoc_Inner<Impl>(1);
    return obj.GetAssoc().Compute() + obj2.Compute() + obj3.Compute();
}

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var outVal : int = test();
    outputBuffer[tid] = outVal;
}
