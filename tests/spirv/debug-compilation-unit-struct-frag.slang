//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment -g2

// Regression test for https://github.com/shader-slang/slang/issues/10906
// A fragment shader with struct-typed input parameters previously caused a crash in
// findDebugScope when emitting DebugGlobalVariable for the promoted entry-point parameters.

struct FragInput
{
    [SystemValue("Position")] var pos : float4;
    var color : float4;
}

[shader("fragment")]
entry_point main(input : FragInput, [SystemValue("Target")] result : out float4)
{
    { result = input.color; return; }
}

// CHECK: DebugCompilationUnit
// CHECK: DebugGlobalVariable
