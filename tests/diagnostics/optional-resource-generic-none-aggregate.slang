// Issue #7878, aggregate-payload variant. When the Optional payload is a struct
// (or tuple/array) that transitively contains an opaque handle, the lowering's
// `emitDefaultConstruct` wraps the inner `DefaultConstruct` in a `MakeStruct`,
// so the diagnostic keys on that nested inst. This test pins the source location
// with a caret to verify the source-loc *scope* in the Optional lowering reaches
// the nested `DefaultConstruct` (a plain `sourceLoc =` on the outer wrapper would
// miss it and the diagnostic would fall back to `findFirstUseLoc`).

//TEST:SIMPLE(diag=CHECK):-target spirv

struct Bundle
{
    var tex : Texture2D;
}

struct Wrapper<T>
{
    var value : T;

    func getMaybe() -> Optional<T>
    {
        return none;
//CHECK:       ^^^^ opaque type in local variable is not supported for Khronos targets
//CHECK:       ^^^^ a resource or other opaque-typed value ('Texture2D') cannot be placed in a function-local variable for Khronos targets (SPIR-V/GLSL) or WGSL; this usually comes from selecting a resource with control flow (e.g. a '?:' or 'if'/'else') or returning one from a function
    }
}

[vk.binding(0, 1)]
param wrapper : Wrapper<Bundle>;

[shader("fragment")]
entry_point fs_main([SystemValue("Target")] result : out float4)
{
    { result = wrapper.getMaybe().value.tex.Load(int3(0)); return; }
}
