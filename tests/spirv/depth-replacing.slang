//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage fragment -entry main

struct PSOut
{
    [SystemValue("Target")] var color : float4;
    [SystemValue("Depth")] var depth : float;
}
// CHECK: OpExecutionMode {{.*}} DepthReplacing

[shader("fragment")]
entry_point main(result : out PSOut)
{
    var psout : PSOut;
    psout.color = float4(1.0f, 0.0f, 0.0f, 1.0f);
    psout.depth = 0.5f;
    { result = psout; return; }
}
