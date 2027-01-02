//TEST:SIMPLE(filecheck=CHECK): -stage compute -entry computeMain -target spirv -O0 -g3
param outputBuffer : RWStructuredBuffer<int>;

// Regression test for shader-slang/slang#11616.
//
// When a [ForceInline] callee is inlined back into its caller, the SPIR-V debug info must restore
// the caller function's own DebugScope before emitting debug records for caller locals — otherwise
// the caller-local `result` DebugValue lands under no enclosing scope.

[ForceInline]
func inlineSingleBasicBlock1(value1 : int, value2 : int) -> int
{
    return value1 * 2 + value2;
}

[ForceInline]
func inlineSingleBasicBlock2(value1 : int, value2 : int) -> int
{
    var result1 : int = inlineSingleBasicBlock1(10, 20);
    return value1 * 2 + value2 + result1;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : int = int(dispatchThreadID.x);
    var result : int = inlineSingleBasicBlock2(16, 10);
    outputBuffer[i] = result;
}

// Identify the caller and enclosing callee scopes used by the restorations below.
// CHECK-DAG: %[[CMNAME:[0-9]+]] = OpString "computeMain"
// CHECK-DAG: %[[CALLER:[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugFunction %[[CMNAME]]
// CHECK-DAG: %[[BB2NAME:[0-9]+]] = OpString "inlineSingleBasicBlock2"
// CHECK-DAG: %[[BB2:[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugFunction %[[BB2NAME]]

// computeMain's own entry scope is a one-operand DebugScope referencing that DebugFunction.
// CHECK: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugScope %[[CALLER]]{{$}}

// inlineSingleBasicBlock2's scope appears twice under computeMain's inline context: once opening
// its own inlined body, once restoring it after the nested inlineSingleBasicBlock1 region returns.
// Both must stay two-operand — a restore nested inside an inlined region keeps that region's
// DebugInlinedAt, so only the outermost restore is one-operand.
// CHECK-COUNT-2: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugScope %[[BB2]] %{{[0-9]+}}{{$}}
// CHECK: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugValue %result1

// Restore computeMain's scope immediately before recording its local result.
// CHECK: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugScope %[[CALLER]]{{$}}
// CHECK-NEXT: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugValue %result

// CHECK-NOT: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugNoScope
