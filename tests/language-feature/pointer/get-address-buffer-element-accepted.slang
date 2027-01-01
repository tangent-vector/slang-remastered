//TEST:SIMPLE(filecheck=CHECK):-stage compute -entry computeMain -target spirv

// Which mutable structured-buffer subscripts `__getAddress` accepts (shader-slang/slang#12581):
// RWStructuredBuffer, RasterizerOrderedStructuredBuffer, a member of such an element, and
// buffers with an explicit layout argument. Every accepted form yields a pointer with the
// default layout, matching `&buf[i]`.

// A front-end rejection aborts before any SPIR-V is emitted, so forbid a diagnostic first,
// then confirm emission reached the entry point. (`error:` — not bare `error` — avoids matching
// the test harness's `standard error = {` wrapper line.)
//CHECK-NOT: error:
//CHECK: OpEntryPoint

struct Elem
{
    var a : int;
    var b : int;
}

param rwBuffer : RWStructuredBuffer<int>;
param rovBuffer : RasterizerOrderedStructuredBuffer<int>;
param rwStructBuffer : RWStructuredBuffer<Elem>;
param rwBuffer140 : RWStructuredBuffer<int, Std140DataLayout>;
param rwBuffer430 : RWStructuredBuffer<int, Std430DataLayout>;

param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    var p1 : int* = __getAddress(rwBuffer[id.x]);
    var p2 : int* = __getAddress(rovBuffer[id.x]);

    // A member of a mutable-buffer element chains through the element.
    var p3 : int* = __getAddress(rwStructBuffer[id.x].b);

    // Regardless of the buffer's layout argument, the pointer has the default layout,
    // so it assigns into a plain `int*`.
    var p4 : int* = __getAddress(rwBuffer140[id.x]);
    var p5 : int* = __getAddress(rwBuffer430[id.x]);

    output[0] = *p1 + *p2 + *p3 + *p4 + *p5;
}
