//TEST:SIMPLE(filecheck=CHECK): -target spirv -capability abort -validate-ir -validate-with-downstream-compiler -O0
//TEST:SIMPLE(filecheck=CHECK): -target spirv -capability abort -validate-ir -validate-with-downstream-compiler -O3

param inputs : StructuredBuffer<uint>[2];
param output : RWStructuredBuffer<uint>;

[noinline]
func accessBuffers(tid : uint3)
{
    // Legalizing this dynamic array access queues its users, including the conversion in the
    // later block. Abort legalization then deletes that conversion before deferred cleanup.
    var localInputs : StructuredBuffer<uint>[2] = StructuredBuffer<uint>[2](inputs[0], inputs[1]);
    let src = localInputs[tid.x & 1];
    if (tid.y == 0)
    {
        abort("stop");
        var view : __UnsizedStructuredBuffer<uint> = src;
        output[0] = view[0];
    }
    else
        output[0] = src[0];
}

// Abort becomes a terminator during SPIR-V legalization, which still visits the helper. Dead-code
// elimination then removes the unreachable helper and its local array of resource pointers,
// which SPIR-V cannot represent. This keeps the test focused on the deleted conversion's lifetime.
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    abort("stop before call");
    accessBuffers(tid);
}

// CHECK: OpAbortKHR
// CHECK-NEXT: OpFunctionEnd
