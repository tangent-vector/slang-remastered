//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    func calc(x : float) -> float;
}

struct A : IInterface
{
    func calc(x : float) -> float { return x * x * x; }
}

struct B : IInterface
{
    func calc(x : float) -> float { return x * x; }
}

struct C : IInterface
{
    func calc(x : float) -> float { return x; }
}

extension<T : IInterface> T
{
    func calcTwice(x : float) -> float
    {
        return this.calc(x) + this.calc(x);
    }
}

func factoryAB(id : uint, x : float) -> IInterface
{
    if (id == 0)
        return A();
    else
        return B();
}

func calcTwice(obj : IInterface, y : float) -> float
{
    return obj.calcTwice(y);
}

// Statically resolvable calls to calcTwice
func f(id : uint, x : float) -> float
{
    return calcTwice(A(), x) + calcTwice(B(), x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 3); // CHECK: 72
}