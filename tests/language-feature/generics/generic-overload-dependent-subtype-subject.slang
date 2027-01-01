//TEST:INTERPRET(filecheck=CHECK):

interface ITag
{
}

struct Tag : ITag
{
}

struct Wrapper<T>
{
    typealias Assoc = T;
}

func pick<T>(value : T) -> int
{
    return 1;
}

func pick<T>(value : T) -> int
    where Wrapper<T>.Assoc : ITag
{
    return 2;
}

func main()
{
    var value : Tag;
    printf("%d\n", pick(value));
    // CHECK: 2
}
