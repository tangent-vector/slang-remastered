// Issue #7878: the default-constructed-opaque-handle rejection is not specific
// to textures. `findUnstorableOpaqueHandleType` returns the leaf handle for any
// image/sampler/subpass/acceleration-structure type (recursing into aggregates),
// so a generic `Optional<T>` specialized to `SamplerState` with a `none` payload
// must be rejected the same way. This guards against a refactor that regresses a
// non-`Texture2D` handle category while the texture case still passes. The main
// optional-resource-generic-none.slang test pins the source location; here we
// match on the message so the assertion is about the `SamplerState` category.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv

struct Wrapper<T>
{
    var value : T;

    func getMaybe() -> Optional<T>
    {
        // CHECK: error[E56004]
        // CHECK: 'SamplerState'
        return none;
    }
}

[vk.binding(0, 1)]
param wrapper : Wrapper<SamplerState>;
param tex : Texture2D;

[shader("fragment")]
entry_point fs_main([SystemValue("Target")] result : out float4)
{
    { result = tex.Sample(wrapper.getMaybe().value, float2(0)); return; }
}
