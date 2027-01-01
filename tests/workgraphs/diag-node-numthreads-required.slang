//TEST:SIMPLE(diag=CHECK_BCAST): -entry broadcastingMain -experimental-feature
//TEST:SIMPLE(diag=CHECK_COAL): -entry coalescingMain -experimental-feature
import experimental.workgraph;

// Test that non-thread-launch node shaders still require a numthreads attribute.

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeDispatchGrid(1, 1, 1)]
//CHECK_BCAST: E31128
//CHECK_BCAST: must specify a '[numthreads]' attribute
entry_point broadcastingMain(output : RWBuffer<int>)
{
    output[0] = 0;
}

[shader("node")]
[NodeLaunch("coalescing")]
//CHECK_COAL: E31128
//CHECK_COAL: must specify a '[numthreads]' attribute
entry_point coalescingMain(output : RWBuffer<int>)
{
    output[0] = 0;
}
