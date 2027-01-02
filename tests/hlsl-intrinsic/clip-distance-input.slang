//TEST:SIMPLE(filecheck=CHECK): -stage fragment -entry fragMain -target spirv

// CHECK: OpDecorate %[[VARNAME:[A-Za-z_0-9]+]] BuiltIn ClipDistance
// CHECK: %[[VARNAME]] = OpVariable %_ptr_Input__arr_float_{{u?}}int_1 Input

[shader("fragment")]
entry_point fragMain([SystemValue("ClipDistance", 0)] flClipDist : float, result : out float4 )
{
    { result = float4(flClipDist); return; }
}