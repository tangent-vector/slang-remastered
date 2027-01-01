//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-stage compute -entry computeMain -target spirv

// Writing with a read-only pointer should be an error

param processMemory : int*;
param output : RWStructuredBuffer<int>;

typealias ReadPtr = Ptr<int, Access.Read, AddressSpace.Device>;

func writeToReadOnlyPointer(ptr : ReadPtr)
{
    // CHECK: error[E30011]
    ptr[0] = 1;
}

func writeToReadOnlyPointerOut(ptrVal : out int)
{
    ptrVal = 1;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // CHECK-NOT: error
    var ptr1 : ReadPtr = ReadPtr(processMemory + id.x);

    // CHECK: error[E30011]
    ptr1[id + 1] = 1;
    // CHECK: error[E30011]
    *ptr1 = 1;

    writeToReadOnlyPointer(ptr1);

    // CHECK: error[E30047]
    writeToReadOnlyPointerOut(ptr1[1]);

    // CHECK: error[E30047]
    writeToReadOnlyPointerOut(*(ptr1+2));

    output[id] = ptr1[id];
}
