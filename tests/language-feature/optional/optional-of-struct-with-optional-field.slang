//TEST:INTERPRET(filecheck=CHECK):

// Checks `none` of an optional type whose value type is a struct with a field of an optional
// type. Lowering the outer `none` fills in a value of the struct, and that value holds a `none`
// of the field's type, which has to be lowered as well.

struct Inner
{
    var limit : Optional<int> = none;
    var count : int = 0;
}

struct Outer
{
    var inner : Optional<Inner> = none;
    var tag : int = 0;
}

func findInner(count : int) -> Optional<Inner>
{
    if (count < 0)
        return none;
    var inner : Inner = Inner();
    inner.count = count;
    if (count > 1)
        inner.limit = count * 10;
    return inner;
}

func findOuter(tag : int) -> Optional<Outer>
{
    if (tag < 0)
        return none;
    var outer : Outer = Outer();
    outer.tag = tag;
    outer.inner = findInner(tag - 1);
    return outer;
}

func describe(outer : Optional<Outer>) -> int
{
    // 0: no outer value; 1: no inner value; 2: no limit; otherwise the limit.
    if (let outerValue = outer)
    {
        if (let innerValue = outerValue.inner)
        {
            if (let limit = innerValue.limit)
                return limit;
            return 2;
        }
        return 1;
    }
    return 0;
}

param outputBuffer : RWStructuredBuffer<int>;

// HLSL-NOT: {{[Mm]akeOptionalNone}}
// HLSL: computeMain
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    outputBuffer[0] = describe(findOuter(int(threadId.x) - 1));
}

func main()
{
    // CHECK: 0 1 2 20 30
    printf("%d %d %d %d %d\n", describe(findOuter(-1)), describe(findOuter(0)),
        describe(findOuter(1)), describe(findOuter(3)), describe(findOuter(4)));
}
