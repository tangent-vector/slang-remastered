//TEST:INTERPRET(filecheck=CHECK):

// Regression test for inferring a missing generic parameter from the interface
// arguments written on another generic parameter's where-clause.

interface IArrayAccessor<T>
{
    func getElement() -> T;
}

struct IntArray : IArrayAccessor<int>
{
    func getElement() -> int
    {
        return 42;
    }
}

func readElement<U, InArray : IArrayAccessor<U>>(array : InArray) -> U
{
    return array.getElement();
}

func main()
{
    var array : IntArray;
    printf("%d\n", readElement(array));
    // CHECK: 42
}
