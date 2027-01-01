//TEST:SIMPLE(filecheck=CHECK):-stage compute -entry computeMain -target spirv

//CHECK: OpEntryPoint
//CHECK-NOT: error

param processMemory : int*;
param output : int*;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var ptr1 : Ptr<int, Access.ReadWrite, AddressSpace.Device> = processMemory + id.x + 5;
    var ptr2 : Ptr<int> = processMemory + id.x + 4;
}