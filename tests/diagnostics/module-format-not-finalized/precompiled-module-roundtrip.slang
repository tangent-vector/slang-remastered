//TEST:SIMPLE(filecheck=PRODUCE, id=compile): -o tests/workgraphs/precompiled-module-roundtrip.slang-module -experimental-feature
//PRODUCE: note[E00088]
import experimental.workgraph;

struct Record
{
    var value : uint;
}

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeDispatchGrid(1, 1, 1)]
[NodeID("DispatchNode")]
[NodeIsProgramEntry]
[numthreads(4, 1, 1)]
entry_point dispatchMain(
    input : DispatchNodeInputRecord<Record>,
    [MaxRecords(1)] output : NodeOutput<Record>,
    [NodeID("ArrayTarget", 1)]
    [NodeArraySize(2)]
    [AllowSparseNodes]
    emptyOutputs : EmptyNodeOutputArray)
{
    var records : GroupNodeOutputRecords<Record> = output.GetGroupNodeOutputRecords(1);
    records.Get().value = input.Get().value;
    records.OutputComplete();
    if (emptyOutputs[0].IsValid())
        emptyOutputs[0].ThreadIncrementOutputCount(1);
    Barrier(
        BarrierMemoryTypeFlags.UAV_MEMORY | BarrierMemoryTypeFlags.NODE_OUTPUT_MEMORY,
        BarrierSemanticFlags.GROUP_SYNC | BarrierSemanticFlags.GROUP_SCOPE);
}

[shader("node")]
[NodeLaunch("coalescing")]
[MaxRecords(4)]
[numthreads(4, 1, 1)]
entry_point coalescingMain(input : GroupNodeInputRecords<Record>, emptyInput : EmptyNodeInput)
{
    var count : uint = input.Count() + emptyInput.Count();
}

[shader("node")]
[NodeLaunch("thread")]
entry_point threadMain(
    input : ThreadNodeInputRecord<Record>,
    [MaxRecords(1)] output : NodeOutput<Record>,
    emptyOutput : EmptyNodeOutput)
{
    var records : ThreadNodeOutputRecords<Record> = output.GetThreadNodeOutputRecords(1);
    records[0].value = input.Get().value;
    records.OutputComplete();
    if (emptyOutput.IsValid())
        emptyOutput.ThreadIncrementOutputCount(1);
}

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeMaxDispatchGrid(1, 1, 1)]
[numthreads(1, 1, 1)]
entry_point maxGridMain([MaxRecords(1)] outputs : NodeOutputArray<Record>)
{
}

//CHK: [NodeLaunch("broadcasting")]
//CHK: [NodeID("DispatchNode", 0)]
//CHK: [NodeIsProgramEntry]
//CHK: DispatchNodeInputRecord
//CHK: [MaxRecords(1)] NodeOutput
//CHK: [NodeID("ArrayTarget", 1)] [NodeArraySize(2)] [AllowSparseNodes] EmptyNodeOutputArray
//CHK: Barrier((UAV_MEMORY | NODE_OUTPUT_MEMORY), (GROUP_SYNC | GROUP_SCOPE));
