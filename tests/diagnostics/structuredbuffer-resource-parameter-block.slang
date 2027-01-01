// Regression test for #10688: a `StructuredBuffer<T>` reached through a
// `ParameterBlock<S>` / `ConstantBuffer<S>` wrapper used to bypass validation
// and crash type legalization with `non-simple operand(s)`.

//TEST:SIMPLE(diag=DIRECT): -target spirv -entry main_direct -stage compute
//TEST:SIMPLE(diag=PB):     -target spirv -entry main_pb -stage compute
//TEST:SIMPLE(diag=CB):     -target spirv -entry main_cb -stage compute
//TEST:SIMPLE(diag=PBARR):  -target spirv -entry main_pbarr -stage compute
//TEST:SIMPLE(diag=DUP):    -target spirv -entry main_dup -stage compute
//TEST:SIMPLE(diag=RW):     -target spirv -entry main_rw -stage compute
//TEST:SIMPLE(diag=FN):     -target spirv -entry main_fn -stage compute
//TEST:SIMPLE(diag=DEEP):   -target spirv -entry main_deep -stage compute
//TEST:SIMPLE(diag=GEN):    -target spirv -entry main_gen -stage compute
//TEST:SIMPLE(diag=NEG,exit-code=0):    -target spirv -entry main_neg -stage compute

param output : RWStructuredBuffer<float>;

struct WithTexture
{
    var tex : Texture2D;
    var scale : float;
}

struct WithSampler
{
    var sampler : SamplerState;
    var pad : float;
}

struct WithArrayed
{
    var layer : Texture2D;
    var bias : float;
}

struct WithDuplicate
{
    var image : Texture2D;
    var weight : float;
}

struct WithRW
{
    var image : Texture2D;
    var weight : float;
}

struct WithFnParam
{
    var image : Texture2D;
    var weight : float;
}

struct WithDeep
{
    var image : Texture2D;
    var weight : float;
}

struct WithGeneric
{
    var image : Texture2D;
    var weight : float;
}

struct WithoutResource
{
    var a : float;
    var b : float;
}

// Resource directly as the StructuredBuffer element, reached through
// ParameterBlock (no intermediate user struct around the resource).
struct PBDirect
{
    var buf : StructuredBuffer<Texture2D>;
}
//DIRECT: resource type in StructuredBuffer
//DIRECT: 'Texture2D' must not be a resource type or contain an opaque handle type

param pbDirect : ParameterBlock<PBDirect>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_direct([SystemValue("DispatchThreadID")] tid : uint3)
{
    output[0] = pbDirect.buf[0].Load(int3(tid.xy, 0)).x;
}

// ParameterBlock<S> wrapper.
struct PB
{
    var b : StructuredBuffer<WithTexture>;
}
//PB: resource type in StructuredBuffer
//PB: 'WithTexture' must not be a resource type or contain an opaque handle type

param pb : ParameterBlock<PB>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_pb()
{
    output[0] = pb.b[0].scale;
}

// ConstantBuffer<S> wrapper.
struct CB
{
    var b : StructuredBuffer<WithSampler>;
}
//CB: resource type in StructuredBuffer
//CB: 'WithSampler' must not be a resource type or contain an opaque handle type

param cb : ConstantBuffer<CB>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_cb()
{
    output[0] = cb.b[0].pad;
}

// Array-of-StructuredBuffer through ParameterBlock.
struct PBArr
{
    var arr : StructuredBuffer<WithArrayed>[4];
}
//PBARR: resource type in StructuredBuffer
//PBARR: 'WithArrayed' must not be a resource type or contain an opaque handle type

param pbArr : ParameterBlock<PBArr>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_pbarr()
{
    output[0] = pbArr.arr[0][0].bias;
}

// Two decl sites sharing one interned `StructuredBuffer<WithDuplicate>` type.
param dup1 : StructuredBuffer<WithDuplicate>;
//DUP: resource type in StructuredBuffer
//DUP: 'WithDuplicate' must not be a resource type or contain an opaque handle type
param dup2 : StructuredBuffer<WithDuplicate>;
//DUP: resource type in StructuredBuffer
//DUP: 'WithDuplicate' must not be a resource type or contain an opaque handle type

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_dup()
{
    output[0] = dup1[0].weight + dup2[0].weight;
}

// RWStructuredBuffer.
param rwBad : RWStructuredBuffer<WithRW>;
//RW: resource type in StructuredBuffer
//RW: 'WithRW' must not be a resource type or contain an opaque handle type

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_rw()
{
    rwBad[0].weight = 1;
}

// Function parameter (and the global feeding it).
param fnSbInput : StructuredBuffer<WithFnParam>;
//FN: resource type in StructuredBuffer
//FN: 'WithFnParam' must not be a resource type or contain an opaque handle type

func useFnSb(fnSb : StructuredBuffer<WithFnParam>) -> float
//FN: resource type in StructuredBuffer
//FN: 'WithFnParam' must not be a resource type or contain an opaque handle type
{
    return fnSb[0].weight;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_fn()
{
    output[0] = useFnSb(fnSbInput);
}

// Depth-2 nesting: bad field is two struct hops below the decl site.
struct Leaf
{
    var buf : StructuredBuffer<WithDeep>;
}
//DEEP: resource type in StructuredBuffer
//DEEP: 'WithDeep' must not be a resource type or contain an opaque handle type

struct MidA
{
    var leaf : Leaf;
}

struct MidB
{
    var a : MidA;
}

param deep : ParameterBlock<MidB>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_deep()
{
    output[0] = deep.a.leaf.buf[0].weight;
}

// Generic specialization: the validator walks `GS<WithGeneric>` after
// `specializeModule` produces it as a concrete struct type.
struct GS<T>
{
    var buf : StructuredBuffer<T>;
}
//GEN: resource type in StructuredBuffer
//GEN: 'WithGeneric' must not be a resource type or contain an opaque handle type

param genericCase : ParameterBlock<GS<WithGeneric>>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_gen()
{
    output[0] = genericCase.buf[0].weight;
}

// Negative case: no annotations under `NEG`, so any diagnostic fails the test.
struct PBOk
{
    var okBuffer : StructuredBuffer<WithoutResource>;
}

param pbOk : ParameterBlock<PBOk>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main_neg()
{
    output[0] = pbOk.okBuffer[0].a;
}
