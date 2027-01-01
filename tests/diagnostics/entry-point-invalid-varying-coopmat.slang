// Test that CoopMat is rejected as an entry-point varying parameter on
// interface-block stages (issue #9449).

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -entry main -stage vertex

import linalg;

[shader("vertex")]
entry_point main(
    m : linalg.CoopMat<float, MemoryScope.CrossDevice, 1, 1, linalg.CoopMatMatrixUse.MatrixA>, [SystemValue("Position")] result : out float4)
//CHECK: CoopMat is not a valid varying type for this stage
{
    { result = float4(0); return; }
}
