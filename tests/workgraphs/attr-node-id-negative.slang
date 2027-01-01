//TEST:SIMPLE(diag=CHECK_GENERIC): -target spirv -stage node -entry main -profile lib_6_8 -experimental-feature
import experimental.workgraph;

struct Record
{
    var value : int;
}

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeDispatchGrid(1, 1, 1)]
[numthreads(1, 1, 1)]
entry_point main<let N : int>(
    [MaxRecords(1)]
    [NodeID("TargetNode", N)]
//CHECK_GENERIC: could not extract value from integer constant
    output : NodeOutput<Record>)
{
}
