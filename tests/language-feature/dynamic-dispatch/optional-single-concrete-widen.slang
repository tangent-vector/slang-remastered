// A direct-payload {FooImpl, none} tagged union can still flow into a wider
// {FooImpl, BarImpl, none} tagged union without losing either the payload or the `none` case.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[anyValueSize(4)]
interface IFoo
{
    func getValue() -> int;
}

struct FooImpl : IFoo
{
    var value : int;
    func getValue() -> int { return value; }
}

struct BarImpl : IFoo
{
    var value : int;
    func getValue() -> int { return value * 10; }
}

func makeFooOrNone(hasValue : bool) -> Optional<IFoo>
{
    if (hasValue)
    {
        var result : FooImpl = FooImpl(7);
        return Optional<IFoo>(result);
    }
    return none;
}

func makeWider(choice : int) -> Optional<IFoo>
{
    if (choice == 2)
    {
        var result : BarImpl = BarImpl(9);
        return Optional<IFoo>(result);
    }
    return makeFooOrNone(choice == 1);
}

func readValue(choice : int) -> int
{
    let value = makeWider(choice);
    if (value.hasValue)
        return value.value.getValue();
    return -1;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = readValue(0); // CHECK: -1
    outputBuffer[1] = readValue(1); // CHECK-NEXT: 7
    outputBuffer[2] = readValue(2); // CHECK-NEXT: 90
}
