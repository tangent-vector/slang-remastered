// conjunction-three-way.slang

// Test that three or more interfaces can be combined with `&`
// and the conjunction is correctly flattened.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IAlpha
{
    func getAlpha() -> int;
}

interface IBeta
{
    func getBeta() -> int;
}

interface IGamma
{
    func getGamma() -> int;
}

// Three-way conjunction in a generic constraint.
func sumAll<T : IAlpha & IBeta & IGamma>(val : T) -> int
{
    return val.getAlpha() + val.getBeta() + val.getGamma();
}

// Two-way subset conjunctions — should also work when the type satisfies all three.
func sumAB<T : IAlpha & IBeta>(val : T) -> int
{
    return val.getAlpha() + val.getBeta();
}

func sumBG<T : IBeta & IGamma>(val : T) -> int
{
    return val.getBeta() + val.getGamma();
}

func sumAG<T : IAlpha & IGamma>(val : T) -> int
{
    return val.getAlpha() + val.getGamma();
}

// Three-way conjunction in an inheritance clause.
struct Triple : IAlpha & IBeta & IGamma
{
    var a : int;
    var b : int;
    var c : int;

    func getAlpha() -> int { return a; }
    func getBeta() -> int  { return b; }
    func getGamma() -> int { return c; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 6
// CHECK: 3
// CHECK: 5
// CHECK: 4
// CHECK: 9
// CHECK: 5
// CHECK: 7
// CHECK: 6
// CHECK: 12
// CHECK: 7
// CHECK: 9
// CHECK: 8
// CHECK: 15
// CHECK: 9
// CHECK: 11
// CHECK: 10

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var t : Triple;
    t.a = tid.x + 1;
    t.b = tid.x + 2;
    t.c = tid.x + 3;
    var base : int = tid.x * 4;
    outputBuffer[base + 0] = sumAll(t);  // a+b+c
    outputBuffer[base + 1] = sumAB(t);   // a+b
    outputBuffer[base + 2] = sumBG(t);   // b+c
    outputBuffer[base + 3] = sumAG(t);   // a+c
}
