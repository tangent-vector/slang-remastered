// Stress test for switch-based dynamic dispatch with 8 conforming types.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

interface ICalc
{
    func calc(x : int) -> int;
}

struct Impl0 : ICalc { func calc(x : int) -> int { return x; } }
struct Impl1 : ICalc { func calc(x : int) -> int { return x + 1; } }
struct Impl2 : ICalc { func calc(x : int) -> int { return x + 2; } }
struct Impl3 : ICalc { func calc(x : int) -> int { return x + 3; } }
struct Impl4 : ICalc { func calc(x : int) -> int { return x + 4; } }
struct Impl5 : ICalc { func calc(x : int) -> int { return x + 5; } }
struct Impl6 : ICalc { func calc(x : int) -> int { return x + 6; } }
struct Impl7 : ICalc { func calc(x : int) -> int { return x + 7; } }

func makeCalc(id : int) -> ICalc
{
    switch (id)
    {
    case 0: return Impl0();
    case 1: return Impl1();
    case 2: return Impl2();
    case 3: return Impl3();
    case 4: return Impl4();
    case 5: return Impl5();
    case 6: return Impl6();
    default: return Impl7();
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    for (var i : int = 0; i < 8; i++)
    {
        var obj : ICalc = makeCalc(i);
        outputBuffer[i] = obj.calc(10);
    }
    // CHECK: 10
    // CHECK: 11
    // CHECK: 12
    // CHECK: 13
    // CHECK: 14
    // CHECK: 15
    // CHECK: 16
    // CHECK: 17
}
