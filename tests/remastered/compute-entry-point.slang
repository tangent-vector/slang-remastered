//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// A compute entry point, declared with `entry_point` and given its stage and the size of
// its thread group by attributes, compiles to a SPIR-V module that declares the entry
// point and its execution mode.
//
// The body of the entry point has no effect that a caller can observe, so the test checks
// the declaration of the entry point and not the code of its body.

// CHECK: OpEntryPoint GLCompute %computeMain "main"
// CHECK: OpExecutionMode %computeMain LocalSize 4 1 1

func triple(x : Int) -> Int
{
    return x * 3;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain()
{
    var total : Int = 0;
    for (var i : Int = 0; i < 4; i += 1)
    {
        total += triple(i);
    }
}
