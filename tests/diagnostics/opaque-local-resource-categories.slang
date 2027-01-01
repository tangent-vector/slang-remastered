// `specializeResourceUsage` exposes the conditional resources returned by `selSampler` and
// `selIfElse` in `main`. `specializeResourceSelections` then branches around their `Sample` calls,
// so these cases must compile without opaque local storage. Neither pass can legalize the
// `SubpassInput` result of `selSubpass`, which must still reach the opaque-storage diagnostic.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -entry main -stage fragment

param t0 : Texture2D<float>; param t1 : Texture2D<float>;
param s0 : SamplerState; param s1 : SamplerState;
param sp0 : SubpassInput<float4>; param sp1 : SubpassInput<float4>;

// SamplerState selected via `?:`.
[noinline]
func selSampler(b : bool) -> SamplerState
{
    return b ? s1 : s0;
}

// The texture is chosen by assignments in the two arms of an `if`/`else`.
[noinline]
func selIfElse(b : bool) -> Texture2D<float>
{
    var r : Texture2D<float>;
    if (b)
        r = t1;
    else
        r = t0;
    return r;
}

// SubpassInput selected via `?:` (Vulkan-only, fragment-stage opaque handle).
[noinline]
func selSubpass(b : bool) -> SubpassInput<float4>
{
    return b ? sp1 : sp0;
}
//CHECK-NOT: opaque-typed value ('SamplerState')
//CHECK-NOT: opaque-typed value ('Texture2D')
//CHECK: opaque-typed value ('SubpassInput') cannot be placed in a function-local variable
//CHECK-NOT: opaque-typed value ('SamplerState')
//CHECK-NOT: opaque-typed value ('Texture2D')

[shader("fragment")]
entry_point main(b : bool, [SystemValue("Target")] result : out float)
{
    var v : float = t0.Sample(selSampler(b), float2(0, 0));
    v += selIfElse(b).Sample(s0, float2(0, 0));
    v += selSubpass(b).SubpassLoad().x;
    { result = v; return; }
}
