// Verify that non-scalar/ordinary-vector abort payload shapes are rejected with E55211.

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -capability abort -capability cooperative_vector -capability cooperative_matrix -capability subgroup_basic

param gTexture : Texture2D;
param gPointer : uint*;

typealias SmallCoopMat =
    linalg.CoopMat<float, MemoryScope.Subgroup, 1, 1, linalg.CoopMatMatrixUse.MatrixA>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point matrixCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    var m : float2x2 = float2x2(1.0, 2.0, 3.0, 4.0);
    abort("m=%f", m);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point arrayCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    var values : uint[4] = uint[4](tid.x, tid.y, tid.z, 0);
    abort("values=%u", values);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point resourceCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    abort("tex=%u", gTexture);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point pointerCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    abort("ptr=%u", gPointer);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point coopVectorCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : CoopVec<float, 4> = CoopVec<float, 4>(1.0, 2.0, 3.0, 4.0);
    abort("coopvec=%f", v);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point coopMatrixCase([SystemValue("DispatchThreadID")] tid : uint3)
{
    var m : SmallCoopMat = SmallCoopMat(1.0);
    abort("coopmat=%f", m);
}

//CHECK: E55211
//CHECK: E55211
//CHECK: E55211
//CHECK: E55211
//CHECK: E55211
//CHECK: E55211
