//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv -stage node -entry main -profile lib_6_8 -experimental-feature

// Work graph APIs must be imported from the experimental workgraph module.

struct Record
{
    var value : int;
}

[shader("node")]
[NodeLaunch("broadcasting")]
//CHECK: unknown attribute 'NodeLaunch'
[NodeDispatchGrid(1, 1, 1)]
//CHECK: unknown attribute 'NodeDispatchGrid'
[NodeMaxDispatchGrid(1, 1, 1)]
//CHECK: unknown attribute 'NodeMaxDispatchGrid'
[NodeID("MissingImport")]
//CHECK: unknown attribute 'NodeID'
[NodeIsProgramEntry]
//CHECK: unknown attribute 'NodeIsProgramEntry'
[numthreads(1, 1, 1)]
entry_point main(
    dispatchInput : DispatchNodeInputRecord<Record>,
    //CHECK: undefined identifier 'DispatchNodeInputRecord'
    threadInput : ThreadNodeInputRecord<Record>,
    //CHECK: undefined identifier 'ThreadNodeInputRecord'
    groupInput : GroupNodeInputRecords<Record>,
    //CHECK: undefined identifier 'GroupNodeInputRecords'
    emptyInput : EmptyNodeInput,
    //CHECK: undefined identifier 'EmptyNodeInput'
    [MaxRecords(1)] output : NodeOutput<Record>,
//CHECK: unknown attribute 'MaxRecords'
//CHECK: undefined identifier 'NodeOutput'
    threadOutput : ThreadNodeOutputRecords<Record>,
    //CHECK: undefined identifier 'ThreadNodeOutputRecords'
    groupOutput : GroupNodeOutputRecords<Record>,
    //CHECK: undefined identifier 'GroupNodeOutputRecords'
    [NodeArraySize(2)] [AllowSparseNodes] outputArray : NodeOutputArray<Record>,
    //CHECK: unknown attribute 'NodeArraySize'
    //CHECK: unknown attribute 'AllowSparseNodes'
    //CHECK: undefined identifier 'NodeOutputArray'
    emptyOutput : EmptyNodeOutput,
    //CHECK: undefined identifier 'EmptyNodeOutput'
    emptyOutputArray : EmptyNodeOutputArray)
//CHECK: undefined identifier 'EmptyNodeOutputArray'
{
    Barrier(BarrierMemoryTypeFlags.UAV_MEMORY, BarrierSemanticFlags.GROUP_SYNC);
    //CHECK: undefined identifier 'Barrier'
    //CHECK: undefined identifier 'BarrierMemoryTypeFlags'
    //CHECK: undefined identifier 'BarrierSemanticFlags'
}
