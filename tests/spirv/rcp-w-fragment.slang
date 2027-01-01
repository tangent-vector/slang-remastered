//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage fragment -fvk-use-dx-position-w

// CHECK: OpFDiv
[shader("fragment")]
entry_point main([SystemValue("Position")] pos : float4, [SystemValue("Target")] result : out float4)
{
    { result = pos; return; }
}