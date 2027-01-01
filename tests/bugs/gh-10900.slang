//TEST:SIMPLE:
interface IBar
{
}

struct Thingy<T: IBar>
{
}

interface IFoo
{
    [mutating]
    func foo<T: IBar>() -> Thingy<T>;
}

struct Foo: IFoo
{
    func foo<T: IBar>() -> Thingy<T>
    {
        return Thingy<T>();
    }
}
