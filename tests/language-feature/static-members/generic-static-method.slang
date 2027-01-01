// generic-static-method.slang

// Confirm that the compiler can handle a generic
// `static` method declaration and call.

//TEST:SIMPLE:

interface IFrobnicator
{
    func frobnicate(value : float) -> float;
}

struct Doubler : IFrobnicator
{
    func frobnicate(value : float) -> float { return 2.0f * value; }
}

struct FrobnicateHelpers
{
    static func doubleFrobnicate<F : IFrobnicator>(f : F, value : float) -> float
    {
        return f.frobnicate(f.frobnicate(value));
    }
}

func test(value : float) -> float
{
    var d : Doubler;
    return FrobnicateHelpers.doubleFrobnicate(d, value);
}
