//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -profile spirv_1_5 -entry main -stage compute

// Test that std430 struct stride is rounded up to alignment.
// A struct ending at byte 28 with alignment 8 (due to uint64_t) must have stride 32.

struct Inner
{
    var a : uint;    // @  0
    var b : uint;    // @  4
    var ptr : uint64_t;  // @  8  (forces alignment = 8)
    var c : int;    // @ 16
    var d : int;    // @ 20
    var e : int;    // @ 24
}

struct Parent
{
    var inner : Inner;
    var after : uint;
}

struct PushConstants { var params : uint64_t; }

// CHECK-DAG: OpMemberDecorate %Parent_std430 1 Offset 32

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(@Uniform pc : PushConstants)
{
    var k : Parent = *reinterpret<LayoutPtr<Parent, Std430DataLayout>>(pc.params);
    reinterpret<LayoutPtr<Parent, Std430DataLayout>>(pc.params).after = uint(k.inner.e) + 1u;
}
