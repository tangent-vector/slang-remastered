// Enum fields in interface implementations are marshalled via their
// underlying integer tag type. This tests that enum values survive
// AnyValue packing and can be used in dispatch for branching logic.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

enum Color
{
    Red = 0,
    Green = 1,
    Blue = 2,
}

enum Priority
{
    Low = 10,
    Medium = 20,
    High = 30,
}

interface IItem
{
    func colorValue() -> int;
    func priorityValue() -> int;
    func combined() -> int;
}

struct TaggedItem : IItem
{
    var color : Color;
    var priority : Priority;
    var multiplier : int;

    func colorValue() -> int { return int(color); }
    func priorityValue() -> int { return int(priority); }
    func combined() -> int { return int(color) + int(priority) * multiplier; }
}

struct SimpleItem : IItem
{
    var color : Color;

    func colorValue() -> int { return int(color); }
    func priorityValue() -> int { return 0; }
    func combined() -> int { return int(color); }
}

func makeItem(id : int) -> IItem
{
    if (id == 0)
    {
        var item : TaggedItem;
        item.color = Color.Blue;
        item.priority = Priority.High;
        item.multiplier = 3;
        return item;
    }
    else
    {
        var item : SimpleItem;
        item.color = Color.Green;
        return item;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // TaggedItem: color=Blue(2), priority=High(30), multiplier=3
    var a = makeItem(id);
    outputBuffer[0] = a.colorValue();
    // CHECK: 2
    outputBuffer[1] = a.priorityValue();
    // CHECK: 30
    outputBuffer[2] = a.combined();
    // CHECK: 92

    // SimpleItem: color=Green(1)
    var b = makeItem(id + 1);
    outputBuffer[3] = b.colorValue();
    // CHECK: 1
    outputBuffer[4] = b.priorityValue();
    // CHECK: 0
    outputBuffer[5] = b.combined();
    // CHECK: 1
}
