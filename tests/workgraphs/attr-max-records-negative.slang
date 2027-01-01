//TEST:SIMPLE(diag=CHECK_GENERIC): -target spirv -stage node -entry main -profile lib_6_8 -experimental-feature -DGENERIC
import experimental.workgraph;

struct Record
{
    var value : int;
}

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeDispatchGrid(1, 1, 1)]
[numthreads(1, 1, 1)]
entry_point main<let N : int>([MaxRecords(N)] output : NodeOutput<Record>)
//CHECK_GENERIC: could not extract value from integer constant
{
}
