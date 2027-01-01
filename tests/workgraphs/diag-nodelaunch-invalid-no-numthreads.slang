//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv -stage node -entry main -profile lib_6_8 -experimental-feature
import experimental.workgraph;

// Test that an invalid NodeLaunch mode does not cascade into a missing-numthreads diagnostic.

[shader("node")]
[NodeLaunch("invalid")]
//CHECK: E31113
//CHECK-NOT: must specify a '[numthreads]' attribute
entry_point main(output : RWBuffer<int>)
{
    output[0] = 0;
}
