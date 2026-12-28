//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry main -profile sm_5_0
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3503: 'main': function return value missing semantics

// CHECK: error[E36107]
// CHECK: entrypoint 'main' uses features that are not available
//CHECK_IGNORE_CAPS-NOT: E36100
import glsl;

[shader("fragment")]
float4 main()
{
    memoryBarrierAtomicCounter();
    return float4(1.0f);
}
