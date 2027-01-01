//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-stage compute -entry computeMain -target spirv

// Tests pointer casting rules: Only explicit casting is allowed between pointer types.
// All implicit conversions between pointer types should fail.
param processMemory : int*;
param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // regular address-of - no error expected
    var rwPtr : Ptr<int, Access.ReadWrite, AddressSpace.Device> = processMemory + id.x;
    // copying a pointer of T* syntax - no error expected
    var copiedPtrOfLegacySyntax : Ptr<int, Access.ReadWrite, AddressSpace.Device> = processMemory;
    // casting to Read ptr - no error expected
    var rPtr : Ptr<int, Access.Read> = Ptr<int, Access.Read>(processMemory + id.x);

    // casting to RW ptr from a R ptr - no error expected
    var p1 : Ptr<int, Access.ReadWrite, AddressSpace.Device> = Ptr<int, Access.ReadWrite, AddressSpace.Device>(rPtr);
    // casting to R ptr from a RW ptr - no error expected
    var p2 : Ptr<int, Access.Read, AddressSpace.Device> = Ptr<int, Access.Read, AddressSpace.Device>(rwPtr);
    // casting to ptr of different type - no error expected
    var p3 : Ptr<float, Access.ReadWrite, AddressSpace.Device> = Ptr<float, Access.ReadWrite, AddressSpace.Device>(rPtr);

    // Cannot implicit cast ptr's
    // CHECK: error[E30019]:
    var p4 : Ptr<float, Access.ReadWrite, AddressSpace.Device> = rPtr;
    // cannot implcitly cast between different access qualifiers
    // CHECK: error[E30019]:
    var p5 : Ptr<int, Access.Read> = Ptr<int, Access.ReadWrite>(processMemory + id.x);
    // cannot implcitly cast between different access qualifiers
    // CHECK: error[E30019]:
    var p6 : Ptr<int, Access.ReadWrite> = Ptr<int, Access.Read>(processMemory + id.x);

    // TODO: Enable this when we allow user-defined group-shared address space, Issue #8173.
    // Cannot cast between different address spaces.
    // CHECK: error[E30080]: ambiguous conversion
    var p7 : Ptr<float, Access.ReadWrite, AddressSpace.GroupShared> = Ptr<float, Access.ReadWrite, AddressSpace.GroupShared>(rwPtr);
    // CHECK: error[E30523]: too many initializers
    var p8 : Ptr<float, Access.ReadWrite, AddressSpace.GroupShared> = Ptr<float, Access.ReadWrite, AddressSpace.GroupShared>(p1);
    // CHECK: error[E30019]:
    var p9 : Ptr<float, Access.ReadWrite, AddressSpace.GroupShared> = rwPtr;

    output[id] = *rwPtr;
}
