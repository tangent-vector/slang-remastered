//TEST:SIMPLE(filecheck=CHECK): -target spirv -g2

// Minimal reproduction: any function with at least one parameter
// triggers the bug where DebugDeclare appears between DebugScope and DebugLine.

param outputBuffer : RWStructuredBuffer<int>;

[noinline]
func funcWithParam(x : int)
{
    outputBuffer[0] = x;
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    funcWithParam(42);
}

// CHECK: ; Function funcWithParam
// CHECK: %funcWithParam = OpFunction
// CHECK: DebugFunctionDefinition {{%[0-9]+}} %funcWithParam
// CHECK-NEXT: {{%[0-9]+}} = OpExtInst %void {{%[0-9]+}} DebugScope
// CHECK-NEXT: {{%[0-9]+}} = OpExtInst %void {{%[0-9]+}} DebugLine
