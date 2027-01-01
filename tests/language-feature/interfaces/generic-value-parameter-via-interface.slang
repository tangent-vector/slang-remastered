//TEST:INTERPRET(filecheck=CHECK):

interface IFoo
{
    func test();
}

struct Foo<let GenericValue : uint> : IFoo
{
    func test()
    {
        printf("GenericValue=%d, value=%d\n", GenericValue, value);
    }

    var value : uint;
}

func testInterfaceAsParameter(foo : IFoo)
{
    foo.test();
}

func testInterfaceAsGeneric<T:IFoo>(foo : T)
{
    foo.test();
}

func main()
{
    // CHECK-COUNT-2:GenericValue=0, value=0
    var foo0 : Foo<0> = Foo<0>(0);
    testInterfaceAsParameter(foo0);
    testInterfaceAsGeneric(foo0);

    // CHECK-COUNT-2:GenericValue=1, value=1
    var foo1 : Foo<1> = Foo<1>(1);
    testInterfaceAsParameter(foo1);
    testInterfaceAsGeneric(foo1);

    // CHECK-COUNT-2:GenericValue=2, value=2
    var foo2 : Foo<2> = Foo<2>(2);
    testInterfaceAsParameter(foo2);
    testInterfaceAsGeneric(foo2);
}
