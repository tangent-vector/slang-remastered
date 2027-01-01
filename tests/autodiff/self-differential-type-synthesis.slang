//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// Test that struct types made up of differentiable members who are self-differential (i.e. their Differential type is the same as their type)
// are considered self-differential as well. We should be able to assign T.Differential = T and T = T.Differential without errors.
// 1

struct Ray : IDifferentiable {
    var a : float;
    var dir : float3; var o : float3;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var ray : Ray = Ray();
    var ray2 : Ray.Differential;

    ray.a = 1.0f;
    ray.o = float3(3.0f, 4.0f, 2.5f);

    ray2 = ray;

    var t : float = 0.0f;
    var dt : float.Differential = 0.0f;

    t = dt;

    outputBuffer[0] = t;
    outputBuffer[1] = ray2.o.y;
    outputBuffer[2] = Ray.dadd(ray2, ray2).a;
}
