//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage fragment -entry main

// Test that a fragment shader that does not modify depth does not
// have a DepthReplacing decoration.

struct PSOut
{
    [SystemValue("Target")] var color : float4;
}
// CHECK-NOT: OpExecutionMode {{.*}} DepthReplacing

// Using SV_Position does not cause us generate DepthReplacing.
[shader("fragment")]
entry_point main([SystemValue("Position")] pos : float4, result : out PSOut)
{
    var psout : PSOut;
    psout.color = pos;
    { result = psout; return; }
}
