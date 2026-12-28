// Regression test for issue #11691: SV_DepthGreaterEqual / SV_DepthLessEqual must
// produce the directional depth execution mode, not just the spec-required DepthReplacing.

// This run passes no -entry/-stage, so it compiles every [shader("fragment")] entry point
// at once; that is why the checks below can name both %FS_WriteDepthGt and %FS_WriteDepthLt.
//TEST:SIMPLE(filecheck=SPV_DIRECT): -target spirv

// SPV_DIRECT-DAG: OpExecutionMode %FS_WriteDepthGt DepthReplacing
// SPV_DIRECT-DAG: OpExecutionMode %FS_WriteDepthGt DepthGreater
// SPV_DIRECT-DAG: OpExecutionMode %FS_WriteDepthLt DepthReplacing
// SPV_DIRECT-DAG: OpExecutionMode %FS_WriteDepthLt DepthLess

[shader("fragment")]
void FS_WriteDepthGt(float a, out float depth: SV_DepthGreaterEqual)
{
    depth = a;
}

[shader("fragment")]
void FS_WriteDepthLt(float a, out float depth: SV_DepthLessEqual)
{
    depth = a;
}

[shader("fragment")]
void FS_WriteDepth(float a, out float depth: SV_Depth)
{
    depth = a;
}
