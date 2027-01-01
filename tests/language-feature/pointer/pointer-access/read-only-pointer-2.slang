//TEST:SIMPLE(filecheck=CHECK):-stage compute -entry computeMain -target spirv

// Tests valid use of read-only pointer

// CHECK: OpEntryPoint
// CHECK-NOT: error

param processMemory : int*;
param output : int*;

typealias ReadPtr = Ptr<int, Access.Read, AddressSpace.Device>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var ptr1 : ReadPtr = ReadPtr(processMemory + id.x);

    output[id] = ptr1[id];
}
