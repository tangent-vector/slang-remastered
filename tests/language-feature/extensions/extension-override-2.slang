//TEST:INTERPRET(filecheck=CHECK):
interface IBar
{}

interface IFoo : IBar
{
    func execute();
}

struct Impl : IFoo
{
    func execute()
    {
        printf("Impl::execute();\n");
    }
}

extension<T:IBar> T : IFoo
{
    func execute()
    {
        printf("Extension::execute();\n");
    }
}

struct Base : IBar{}

func test<T:IFoo>(t : T)
{
    t.execute();
}

func main()
{
    // CHECK: Impl::execute();
    var f : Impl;
    test(f);
    // CHECK: Extension::execute();
    var b : Base;
    test(b);
}