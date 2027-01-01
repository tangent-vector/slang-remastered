//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type -Xslang -g2

// Test that debug information does not keep a copy of a whole value that the program reads only
// by element. Each function below loads a whole `Table<int>` and reads one element of it per
// loop iteration. With debug information, the instructions between the load and the read include
// the line and scope markers and the debug variables of `total` and `i`, none of which writes
// `table`. A local of a generic struct type has no debug variable of its own, so no debug
// instruction uses the loaded value.

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Table<T>
{
    var values : T[16];

    [ForceInline]
    func get(index : int) -> T { return values[index]; }
}

// CHECK-LABEL: sumThroughLet_0(
// CHECK-NOT: Table_{{[0-9]+}} _S
func sumThroughLet(first : int) -> int
{
    var table : Table<int>;
    for (var i : int = 0; i < 16; i++)
        table.values[i] = first + i;
    let bound = table;
    var total : int = 0;
    for (var i : int = 0; i < 16; i++)
        total += bound.values[i];
    return total;
}

// CHECK-LABEL: sumThroughInlinedMethod_0(
// CHECK-NOT: Table_{{[0-9]+}} _S
func sumThroughInlinedMethod(first : int) -> int
{
    var table : Table<int>;
    for (var i : int = 0; i < 16; i++)
        table.values[i] = first + i;
    var total : int = 0;
    for (var i : int = 0; i < 16; i++)
        total += table.get(i);
    return total;
}

// A store to `table` between the load and the reads keeps the copy, with or without debug
// information: `bound` holds the elements from before the store.
//
// CHECK-LABEL: sumAfterModification_0(
// CHECK: Table_{{[0-9]+}} _S{{[0-9]+}} = table_{{[0-9]+}};
func sumAfterModification(first : int) -> int
{
    var table : Table<int>;
    for (var i : int = 0; i < 16; i++)
        table.values[i] = first + i;
    let bound = table;
    table.values[3] = 100;
    var total : int = table.values[3];
    for (var i : int = 0; i < 16; i++)
        total += bound.values[i];
    return total;
}

// CHECK-LABEL: computeMain(
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var first : int = int(dispatchThreadID.x);

    // BUF: {{^}}120{{$}}
    outputBuffer[0] = sumThroughLet(first);
    // BUF-NEXT: {{^}}120{{$}}
    outputBuffer[1] = sumThroughInlinedMethod(first);
    // BUF-NEXT: {{^}}220{{$}}
    outputBuffer[2] = sumAfterModification(first);
}
