//TEST:INTERPRET(filecheck=CHECK):

interface IFoo
{
    func get_result() -> int;
}

struct FooImpl : IFoo
{
    func get_result() -> int { return data; }
    var data : int;
}

func generate_foo(i : int) -> Optional<IFoo>
{
    if (i % 5 == 0)
    {
        var result : FooImpl = FooImpl();
        result.data = i;
        return Optional<IFoo>(result);
    }
    else
    {
        return Optional<IFoo>();
    }
}

func main()
{
    // CHECK: hasValue: 1
    let result_foo = generate_foo(100);
    printf("hasValue: %d\n", int(result_foo.hasValue));
}
