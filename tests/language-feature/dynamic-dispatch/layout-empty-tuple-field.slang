// Tuple<> (empty tuple, zero-size type) as a field in an interface
// implementation alongside other fields. Tests that AnyValue packing
// handles zero-size struct fields correctly.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IItem
{
    func getValue() -> float;
}

struct EmptyTupleItem : IItem
{
    var empty : Tuple<>;
    var value : float;

    func getValue() -> float { return value; }
}

struct SingleTupleItem : IItem
{
    var single : Tuple<float>;

    init(f : float)
    {
        single = makeTuple(f);
    }

    func getValue() -> float { return single._0; }
}

func makeItem(id : int) -> IItem
{
    if (id == 0)
    {
        var item : EmptyTupleItem;
        item.value = 42.0;
        return item;
    }
    else
    {
        return SingleTupleItem(7.5);
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // EmptyTupleItem: value = 42.0
    var a = makeItem(id);
    outputBuffer[0] = a.getValue();
    // CHECK: 42.0

    // SingleTupleItem: single._0 = 7.5
    var b = makeItem(id + 1);
    outputBuffer[1] = b.getValue();
    // CHECK: 7.5

    // Verify dispatch returns correct impl for each path
    outputBuffer[2] = a.getValue() + b.getValue();
    // CHECK: 49.5

    outputBuffer[3] = b.getValue() - a.getValue();
    // CHECK: -34.5
}
