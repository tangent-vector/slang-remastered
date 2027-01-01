//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct DisneyBRDFPattern
{
    var baseColor : float3;
    var normal : float3;
    var specular : float; var metallic : float; var roughness : float;
    var opacity : float;
    var emmissive : float3;
    var ambientOcclusion : float;
}

struct VertexPosition
{
    var pos : float3;
    var normal : float3;
    var uv : float2;
}

struct CameraView
{
    var camPos : float3;
    var camDir : float3;
}

interface IVertexInterpolant
{
    func getVertexColor(index : int) -> float4;
    func getVertexColorCount() -> int;
    func getUV(index : int) -> float2;
    func getUVCount() -> int;
}

interface IDisneyBRDFPattern
{
    func evalPattern<TVertexInterpolant:IVertexInterpolant>(
        cam : CameraView,
        vWorld : VertexPosition,
        vObject : VertexPosition,
        interpolants : TVertexInterpolant) -> DisneyBRDFPattern;
}

struct StandardVertexInterpolant : IVertexInterpolant
{
    func getVertexColor(index : int) -> float4 { return float4(0.0); }
    func getVertexColorCount() -> int { return 0;}
    func getUV(index : int) -> float2 { return float2(0.0); }
    func getUVCount() -> int {return 1; }
}

struct MaterialPattern1 : IDisneyBRDFPattern
{
    func evalPattern<TVertexInterpolant:IVertexInterpolant>(
        cam : CameraView,
        vWorld : VertexPosition,
        vObject : VertexPosition,
        interpolants : TVertexInterpolant) -> DisneyBRDFPattern
    {
        var rs : DisneyBRDFPattern;
        rs.baseColor = float3(0.5);
        rs.opacity = 1.0;
        return rs;
    }
}

func test<TVertexInterpolant:IVertexInterpolant, TPattern : IDisneyBRDFPattern>(vertInterps : TVertexInterpolant, pattern : TPattern) -> float
{
    var cam : CameraView = CameraView();
    var vW : VertexPosition = VertexPosition(); var vO : VertexPosition = VertexPosition();
    var rs : DisneyBRDFPattern = pattern.evalPattern(cam, vW, vO, vertInterps);
    return rs.baseColor.x;
}
[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var vertInterp : StandardVertexInterpolant;
    var mp1 : MaterialPattern1;
	var outVal : float = test<StandardVertexInterpolant, MaterialPattern1>(vertInterp, mp1);
	outputBuffer[dispatchThreadID.x] = outVal;
}
