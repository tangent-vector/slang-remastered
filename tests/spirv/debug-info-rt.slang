//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage miss -g2

struct TestType
{
    var color : float4;
    var normal : float3;
}

[shader("miss")]
entry_point main(t : inout TestType)
{
    t.color = float4(1, 1, 1, 1);
    t.normal = float3(1, 0, 0);
}

// CHECK: OpEntryPoint MissKHR %main "main" %t_0
// CHECK: OpExtInst %void %{{.*}} DebugGlobalVariable {{.*}} %t_0
