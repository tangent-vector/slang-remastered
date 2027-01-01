// TriHit and CurveHit are both given explicit conformance ID 0 for IHit. Only one of them could
// be reached from ID 0, so the compiler reports the collision instead of silently dropping one.

//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain -conformance "TriHit:IHit=0" -conformance "CurveHit:IHit=0"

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

param hitID : uint;
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = createDynamicObject<IHit, int>(hitID, 0).tag();
    //CHECK: error E50105
    //CHECK: Sequential ID '0' is assigned to both
}
