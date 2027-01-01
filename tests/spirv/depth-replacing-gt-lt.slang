//TEST:SIMPLE(filecheck=CHECK): -target spirv
// CHECK: OpExecutionMode {{.*}} DepthReplacing
// CHECK: OpExecutionMode %FS_WriteDepthGt DepthGreater
// CHECK: OpExecutionMode %FS_WriteDepthLt DepthLess

[shader("fragment")]
entry_point FS_WriteDepthGt(a : float, [SystemValue("DepthGreaterEqual")] depth : out float)
{
    depth = a;
}

[shader("fragment")]
entry_point FS_WriteDepthLt(a : float, [SystemValue("DepthLessEqual")] depth : out float)
{
    depth = a;
}
