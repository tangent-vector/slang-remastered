//TEST:SIMPLE(filecheck=CHK): -target spirv -entry computeMain

struct TangentSpace
{
    static @Compile let localNormal : float3 = float3(0, 1, 0);

    var tangentTransform : float4x4;
    var geometryNormal : float3;
	
    init(normal : float3, inRay : float3)
    {
        // Should not warn here
        tangentTransform = getMatrix(normal, inRay);
        geometryNormal = localNormal;
    }

    func getMatrix(normal : float3, inRay : float3) -> float4x4
    {
        return float4x4(0.0f);
    }
}

//CHK-NOT: warning 41020
//CHK-NOT: warning 41021

[Shader("compute")]
[NumThreads(4, 1, 1)]
func computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
}

