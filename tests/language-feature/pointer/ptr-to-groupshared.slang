//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -g0

// By default slang-test uses `-g` and it requires `VariablePointers`, which
// doesn't produce the correct result due to the bug on the graphics driver.
// Tracked by github issue #9061

// Tests if we handle passing groupshared address-space pointers correctly to a function
// when that data-type needs legalization (Data -> Data_natural due to `lower-buffer-element-type`).
// CHECK: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 0

struct Data
{
    var value1 : int;
    var value2 : int;
}

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : int*;
@Group var shared : Data;

func foo(ptr : Ptr<Data, Access.ReadWrite, AddressSpace.GroupShared>)
{
    outputBuffer[0] = ptr.value1;
    outputBuffer[1] = ptr.value2;
}

[shader("compute")]
[numthreads(3, 1, 1)]
entry_point computeMain([SystemValue("GroupThreadID")] group_thread_id : uint3)
{
    shared = Data(1, 2);
    foo(__getAddress(shared));
}
