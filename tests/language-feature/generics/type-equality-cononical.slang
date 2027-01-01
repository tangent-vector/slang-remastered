//TEST:SIMPLE(filecheck=CHECK):
//TEST:INTERPRET(filecheck=ICHECK):

interface MyInterface
{
    associatedtype CompatibilityClass;

    func f<Other : MyInterface>(other : Other) -> This where Other.CompatibilityClass == This.CompatibilityClass;

    func g<Other : MyInterface>(other : Other) -> This where This.CompatibilityClass == Other.CompatibilityClass;

    func toCompat() -> CompatibilityClass;
}

struct MyCompatibilityClass {}

struct MyStruct<T> : MyInterface
{
    typealias CompatibilityClass = MyCompatibilityClass;

    func f<Other : MyInterface>(other : Other) -> This where CompatibilityClass == Other.CompatibilityClass
    {
        return this;
    }

    func g<Other : MyInterface>(other : Other) -> This where MyCompatibilityClass == Other.CompatibilityClass
    {
        return this;
    }
    
    func toCompat() -> CompatibilityClass
    {
        return MyCompatibilityClass();
    }
}

struct TestInt : MyInterface
{
    typealias CompatibilityClass = int;
    var value : int;

    init(v : int)
    {
        value = v;
    }

    func f<Other : MyInterface>(other : Other) -> This where CompatibilityClass == Other.CompatibilityClass
    {
        return this;
    }

    func g<Other : MyInterface>(other : Other) -> This where int == Other.CompatibilityClass
    {
        return this;
    }

    func toCompat() -> int
    {
        return value;
    }
}

func test<T : MyInterface>(t : T)
    where int == T.CompatibilityClass
{
    printf("Success x %d!", t.toCompat());
}

func main()
{
    var t : TestInt = TestInt(12);
    test(t);
}

// CHECK-NOT: 30406
// CHECK-NOT: 30404
// CHECK-NOT: 30405

// ICHECK: Success x 12!