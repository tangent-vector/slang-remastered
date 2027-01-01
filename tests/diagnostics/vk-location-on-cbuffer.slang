// Regression test for shader-slang/slang#6216: `[[vk::location]]` on a constant
// buffer / resource is silently ignored (the binding auto-allocates in
// declaration order); the compiler now errors (E39021) and points at
// `[[vk::binding]]`. Non-exhaustive FileCheck on `-target spirv`.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -entry main

struct Matrices
{
    var mvp : float4x4;
}

// Misuse on a constant buffer -> E39021. (Code and message render on separate
// lines, so match them with separate CHECK directives.)
// CHECK: error{{.*}}39021
// CHECK: is not allowed on 'matrices'
[vk.location(0)]
param matrices : ConstantBuffer<Matrices>;

// Same misuse on any resource, not just `ConstantBuffer`.
// CHECK: error{{.*}}39021
// CHECK: is not allowed on 'tex'
[vk.location(1)]
param tex : Texture2D;

// Legitimate varying use must NOT error (regression guard).
// CHECK-NOT: is not allowed on 'uv'

[shader("fragment")]
entry_point main([vk.location(0)] uv : float2, [SystemValue("Target")] result : out float4)
{
    { result = float4(uv, 0.0, 0.0); return; }
}
