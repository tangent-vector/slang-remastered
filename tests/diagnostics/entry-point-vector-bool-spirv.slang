// Test that vector<bool> is rejected as a varying parameter when targeting SPIR-V
// on interface-block stages (issue #9452).

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -entry main -stage vertex

[shader("vertex")]
entry_point main(b : vector<bool, 4>, [SystemValue("Position")] result : out float4)
//CHECK: vector<bool> is not a valid SPIR-V varying type for this stage
{
    { result = float4(0); return; }
}
