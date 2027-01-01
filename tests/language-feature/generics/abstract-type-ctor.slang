//TEST:INTERPRET(filecheck=CHECK):

// Verify constructor lookup still works through abstract or symbolic types
// that arise from recursive pack-branch structures.

interface IFoo
{
    init(x : int);
    init(x : float, y : float);
    func eval() -> int;
}

struct FooImpl : IFoo
{
    var value : int;

    init(x : int)
    {
        value = x + 1;
    }

    init(x : float, y : float)
    {
        value = int(x * 10.0f + y * 10.0f);
    }

    func eval() -> int
    {
        return value;
    }
}

func fromIntCtor<T : IFoo>() -> int
{
    var value : T = T(41);
    return value.eval();
}

func fromFloatCtor<T : IFoo>() -> int
{
    var value : T = T(1.0f, 2.0f);
    return value.eval();
}

func main()
{
    printf("%d\n", fromIntCtor<FooImpl>());
    // CHECK: 42

    printf("%d\n", fromFloatCtor<FooImpl>());
    // CHECK: 30
}
