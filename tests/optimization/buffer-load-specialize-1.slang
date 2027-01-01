//TEST:SIMPLE(filecheck=SPV): -target spirv

struct Bottom
{
    var bigArray : float[1024];
    // SPV: %Bottom_bottomGetValue = OpFunction %float None %{{.*}}
    // SPV-NEXT: %{{.*}} = OpFunctionParameter %int
    // SPV-NEXT: OpLabel
    // SPV-NOT: OpCompositeConstruct
    // SPV: OpFunctionEnd

    // SPV: %Bottom_bottomGetValue_0 = OpFunction %float None %{{.*}}
    // SPV-NEXT: %{{.*}} = OpFunctionParameter %int
    // SPV-NEXT: OpLabel
    func bottomGetValue(index : int) -> float { return bigArray[index]; }
}

struct Root
{
    var bottom1 : Bottom;
    var bottom2 : Bottom;
}

param cb : ConstantBuffer<Root>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = cb.bottom1.bottomGetValue(0);
    outputBuffer[1] = cb.bottom2.bottomGetValue(1);
    outputBuffer[2] = cb.bottom2.bottomGetValue(2);
}
