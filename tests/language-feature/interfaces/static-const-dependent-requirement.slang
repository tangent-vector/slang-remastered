//TEST:INTERPRET(filecheck=CHECK):

struct Wrapper<let N : uint>
{
    var value : int;
}

interface IWrapperRequirement
{
    static @Compile let kWidth : uint;

    func make() -> Wrapper<kWidth>;
}

struct WrapperRequirementImpl<let TWidth : uint> : IWrapperRequirement
{
    static @Compile let kWidth : uint = TWidth;

    func make() -> Wrapper<kWidth>
    {
        var result : Wrapper<kWidth> = Wrapper<kWidth>(int(kWidth));
        return result;
    }
}

func readIndirect<T : IWrapperRequirement>(value : T) -> int
{
    let result = value.make();
    return result.value;
}

func main()
{
    var value : WrapperRequirementImpl<7> = WrapperRequirementImpl<7>();
    let result = value.make();
    printf("%d\n", result.value);
    // CHECK: 7

    printf("%d\n", readIndirect(value));
    // CHECK: 7
}
