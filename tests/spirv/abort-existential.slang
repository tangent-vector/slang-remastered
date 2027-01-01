//TEST:SIMPLE(filecheck=CHECK): -target spirv -capability abort

// End-to-end coverage for abort() inside code using an interface-typed
// (existential) value: the `t.val()` condition uses dynamic interface dispatch,
// and passing `t` itself to abort makes legalizeAbort forward the pair-flavor
// ordinary half. The resulting message payload must carry the scalar uint
// value, not the existential metadata side.

interface IThing
{
    func val() -> uint;
}

extension uint : IThing
{
    func val() -> uint { return this; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var t : IThing = tid.x;
    if (t.val() > 100)
    {
        abort("val=%u", t);
    }
}

// CHECK: OpCapability AbortKHR
// CHECK: %AbortMessage = OpTypeStruct %_arr_uint_int_2 %uint
// CHECK: OpAbortKHR %AbortMessage
