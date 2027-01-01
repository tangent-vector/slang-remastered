// Regression test for https://github.com/shader-slang/slang/issues/14698 (case A).
//
// TriHit and CurveHit get explicit conformance IDs 0 and 1. InvalidHit is never registered;
// it is only constructed statically, so the compiler assigns its ID automatically. The
// automatic ID must skip the explicit ones, otherwise InvalidHit takes ID 0 and
// `createDynamicObject<IHit>(0, ...)` builds an InvalidHit instead of a TriHit.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set hitIDs = ubuffer(data=[0 1 99], stride=4)
param hitIDs : StructuredBuffer<uint>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: type_conformance TriHit:IHit = 0
//TEST_INPUT: type_conformance CurveHit:IHit = 1

interface IHit
{
    func tag() -> int;
}

struct TriHit : IHit
{
    var d : int;
    func tag() -> int { return 100; }
}

struct CurveHit : IHit
{
    var d : int;
    func tag() -> int { return 200; }
}

struct InvalidHit : IHit
{
    var d : int;
    func tag() -> int { return -1; }
}

func make(id : uint) -> IHit
{
    // 99 selects the statically constructed InvalidHit; it matches hitIDs[2] above.
    if (id == 99)
        return InvalidHit();
    return createDynamicObject<IHit, int>(id, 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK: 100
    outputBuffer[0] = make(hitIDs[0]).tag();
    // CHECK: 200
    outputBuffer[1] = make(hitIDs[1]).tag();
    // CHECK: -1
    outputBuffer[2] = make(hitIDs[2]).tag();
}
