//TEST:INTERPRET(filecheck=CHECK):

interface IStaticSizedArrayMethod
{
    static @Compile let kInputWidth : uint;
    static @Compile let kOutputWidth : uint;

    func eval(input : int[kInputWidth], output : out int[kOutputWidth]);
}

struct StaticSizedArrayImpl<let TInputWidth : uint, let TOutputWidth : uint>
    : IStaticSizedArrayMethod
{
    static @Compile let kInputWidth : uint = TInputWidth;
    static @Compile let kOutputWidth : uint = TOutputWidth;

    func eval(input : int[kInputWidth], output : out int[kOutputWidth])
    {
        for (var i : uint = 0; i < kOutputWidth; ++i)
        {
            output[i] = input[0] + int(i);
        }
    }
}

func main()
{
    var value : StaticSizedArrayImpl<2, 3> = StaticSizedArrayImpl<2, 3>();
    var input : int[2] = int[2](10, 20);
    var output : int[3] = int[3]();
    value.eval(input, output);
    printf("%d %d %d\n", output[0], output[1], output[2]);
    // CHECK: 10 11 12
}
