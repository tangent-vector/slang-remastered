// Bare vector fields (float2, float3, float4) in interface implementations.
// Each vector type packs multiple scalar components into AnyValue storage;
// this verifies that all components survive the marshalling round-trip
// and remain usable for per-component access and vector arithmetic.
// The two implementations have different payload sizes (24 vs 28 bytes)
// to exercise the differing-size AnyValue marshalling path.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IVecField
{
    func readX() -> float;
    func readY() -> float;
    func readZ() -> float;
    func readW() -> float;
    func dotProduct() -> float;
    func vecLength() -> float;
    func normalizeCheck() -> float;
}

// 6 floats = 24 bytes payload
struct TwoVec3 : IVecField
{
    var position : float3;
    var velocity : float3;

    func readX() -> float { return position.x; }
    func readY() -> float { return position.y; }
    func readZ() -> float { return position.z; }
    func readW() -> float { return velocity.y; }
    func dotProduct() -> float { return dot(position, velocity); }
    func vecLength() -> float { return length(position); }
    func normalizeCheck() -> float { return length(normalize(position)); }
}

// 7 floats = 28 bytes payload (different size from TwoVec3)
struct ColorData : IVecField
{
    var color : float4;
    var uv : float2;
    var intensity : float;

    func readX() -> float { return color.x; }
    func readY() -> float { return color.y; }
    func readZ() -> float { return color.z; }
    func readW() -> float { return color.w; }
    func dotProduct() -> float { return dot(uv, float2(color.x, color.y)) * intensity; }
    func vecLength() -> float { return length(uv); }
    func normalizeCheck() -> float { return length(normalize(uv)); }
}

func makeVecData(id : int) -> IVecField
{
    if (id == 0)
    {
        var v : TwoVec3;
        v.position = float3(3.0, 0.0, 4.0);
        v.velocity = float3(1.0, 2.0, 0.0);
        return v;
    }
    else
    {
        var v : ColorData;
        v.color = float4(1.0, 2.0, 0.0, 0.5);
        v.uv = float2(3.0, 4.0);
        v.intensity = 2.0;
        return v;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // TwoVec3: position=(3,0,4), velocity=(1,2,0)
    var a = makeVecData(id);
    outputBuffer[0] = a.readX();
    // CHECK: 3.0
    outputBuffer[1] = a.readY();
    // CHECK: 0.0
    outputBuffer[2] = a.readZ();
    // CHECK: 4.0
    outputBuffer[3] = a.readW();
    // CHECK: 2.0
    outputBuffer[4] = a.dotProduct();
    // CHECK: 3.0
    outputBuffer[5] = a.vecLength();
    // CHECK: 5.0
    outputBuffer[6] = a.normalizeCheck();
    // CHECK: 1.0

    // ColorData: color=(1,2,0,0.5), uv=(3,4), intensity=2
    var b = makeVecData(id + 1);
    outputBuffer[7] = b.readX();
    // CHECK: 1.0
    outputBuffer[8] = b.readY();
    // CHECK: 2.0
    outputBuffer[9] = b.readZ();
    // CHECK: 0.0
    outputBuffer[10] = b.readW();
    // CHECK: 0.5
    outputBuffer[11] = b.dotProduct();
    // CHECK: 22.0
    outputBuffer[12] = b.vecLength();
    // CHECK: 5.0
    outputBuffer[13] = b.normalizeCheck();
    // CHECK: 1.0
}
