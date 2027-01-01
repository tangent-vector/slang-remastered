// COM interfaces only: __ref/__constref are allowed (vtable dispatch).
// No diagnostic 52010 expected. Regular interfaces tested in diagnose-ref-regular-and-mixed.slang.
//TEST:SIMPLE(filecheck=CHECK): -target spirv
//
// Target support: COM is documented as "valid only on CPU target" (core.meta.slang).
// In practice the compiler accepts COM interfaces for spirv, hlsl, and cuda; this test
// runs on those targets to document compiler behavior.

// COM interfaces use vtable-based dispatch (pointer indirection) rather
// than the tagged union (AnyValue) packing used by regular interfaces in
// dynamic dispatch. Because vtable dispatch preserves the original object
// layout, __ref and __constref are compatible with COM interfaces.

[com_interface]
[uuid("00000000-0000-0000-0000-000000000001")]
interface ICOMExample
{
    func getValue() -> float;
    func setValue(v : float);
}

// CHECK-NOT: E52010{{.*}}ICOMExample
// CHECK-NOT: E52010{{.*}}COMContainer

// Vtable dispatch: __ref to a COM interface is a direct pointer to
// the object, so reference semantics work correctly.
func processCOMRef(obj : ref ICOMExample) -> float
{
    return obj.getValue();
}

func processCOMConstref(obj : borrow ICOMExample) -> float
{
    return obj.getValue();
}

// Mutation through __ref is also valid for COM interfaces since the
// reference points to the actual object, not a packed representation.
func modifyCOMRef(obj : ref ICOMExample)
{
    obj.setValue(42.0);
}

// A struct whose only interface member is COM should also be allowed,
// since no AnyValue packing is involved.
struct COMContainer
{
    var comObj : ICOMExample;
}

func processCOMContainerRef(c : ref COMContainer) -> float
{
    return c.comObj.getValue();
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // COM-only code path; no regular interface or MixedContainer here.
    outputBuffer[0] = 0.0;
}
