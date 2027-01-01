//TEST:SIMPLE(diag=CHECK): -experimental-feature
import experimental.workgraph;

// Test that node entry points must specify a NodeLaunch mode.

[shader("node")]
//CHECK: E31127
//CHECK: must specify a '[NodeLaunch]' attribute
[numthreads(1, 1, 1)]
entry_point main(output : RWBuffer<int>)
{
    output[0] = 0;
}
