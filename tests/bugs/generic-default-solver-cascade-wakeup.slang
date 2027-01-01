//TEST:INTERPRET(filecheck=CHECK):

// Regression test for the generic solver work list waking dependent defaults
// after a witness constraint discovers an ordinary argument.

interface IData
{
    func getValue() -> int;
}

interface IElement
{
    associatedtype DataType : IData;
}

interface IBox<T : IElement>
{
    func getElement() -> T;
}

struct GoodData : IData
{
    func getValue() -> int
    {
        return 64;
    }
}

struct GoodElement : IElement
{
    typealias DataType = GoodData;
}

struct GoodBox : IBox<GoodElement>
{
    func getElement() -> GoodElement
    {
        return GoodElement();
    }
}

func readBox<T : IElement, U : IData = T.DataType, Box : IBox<T>>(box : Box) -> U
{
    return U();
}

func main()
{
    var box : GoodBox;
    printf("%d\n", readBox(box).getValue());
    // CHECK: 64
}
