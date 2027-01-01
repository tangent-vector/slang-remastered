//TEST:INTERPRET(filecheck=CHECK):

// Regression test for generic type aliases whose default type argument is an
// associated type that has its own interface constraint.

interface IData
{
    func getValue() -> int;
}

interface IElement
{
    associatedtype DataType : IData;
}

struct Box<T : IData>
{
    var value : T;

    init()
    {
        value = T();
    }

    func read() -> int
    {
        return value.getValue();
    }
}

typealias DefaultedBox<T : IElement, U : IData = T.DataType> = Box<U>;

struct UsesDefault<T : IElement>
{
    var value : DefaultedBox<T>;
}

struct FloatData : IData
{
    func getValue() -> int
    {
        return 31;
    }
}

struct FloatElement : IElement
{
    typealias DataType = FloatData;
}

param gValue : UsesDefault<FloatElement>;

func main()
{
    var box : DefaultedBox<FloatElement>;
    printf("%d\n", box.read());
    // CHECK: 31
}
