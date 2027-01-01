//TEST:INTERPRET(filecheck=CHECK):

interface IGenericThisSizedArray<T>
{
    static @Compile let Size : int;

    init(data : T[This.Size]);
    func get(index : int) -> T;
}

struct GenericThisSizedArrayImpl<T, let N : int> : IGenericThisSizedArray<T>
{
    static @Compile let Size : int = N;
    var data : T[N];

    init(input : T[Size])
    {
        for (var i : int = 0; i < Size; ++i)
            data[i] = input[i];
    }

    func get(index : int) -> T
    {
        return data[index];
    }
}

func main()
{
    var input : int[3] = int[3](4, 5, 6);
    var value : GenericThisSizedArrayImpl<int, 3> = GenericThisSizedArrayImpl<int, 3>(input);
    printf("%d %d\n", value.get(0), value.get(2));
    // CHECK: 4 6
}
