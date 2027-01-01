// Regression test for https://github.com/shader-slang/slang/issues/14652.
//
// Byte-address-buffer loads on SPIR-V legalize into loads from equivalent
// structured-buffer views, one per (buffer, element type). A ByteAddressBuffer
// parameter whose argument comes from the descriptor heap used to survive
// call specialization, so legalizing its load retyped the shared
// ByteAddressBuffer type instruction module-wide and a differently-typed load
// elsewhere reused the wrongly-typed view, failing spirv-val with a
// type-mismatched OpAccessChain. Call specialization now recognizes a
// descriptor-heap fetch as a specializable argument (it is a pure opaque-handle
// selection with the same (heap, index) shape as an element access), so the
// fetch moves into the specialized callee and every access takes its own
// element-type view.
//
// The last entry pins the mixed-signature shape: a heap-fetched texture and a
// heap-fetched byte-address buffer in one call, next to a differently-typed
// global load. Specialization is all-or-nothing, so widening the fetch form to
// every resource-heap fetch is what lets that call specialize at all.
//
// Every entry is gated on spirv-val via -validate-with-downstream-compiler,
// and the CHECK lines additionally pin the emitted typed structured-buffer
// blocks, so the test still fails on a broken compiler on machines where the
// harness strips the validator option: a view at the accessed element type
// (e.g. a float-element block for `buf`) never exists on the broken compiler,
// because that is the bug.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry main -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler
//TEST:SIMPLE(filecheck=SWAP): -target spirv-asm -entry mainSwapped -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler
//TEST:SIMPLE(filecheck=HELPERS): -target spirv-asm -entry mainHeapHelpers -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler
//TEST:SIMPLE(filecheck=NOINLINE): -target spirv-asm -entry mainNoInline -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler
//TEST:SIMPLE(filecheck=RW): -target spirv-asm -entry mainRW -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler
//TEST:SIMPLE(filecheck=MIXED): -target spirv-asm -entry mainMixedSig -stage compute -capability spvDescriptorHeapEXT -validate-with-downstream-compiler

param buf : ByteAddressBuffer;
param rwBuf : RWByteAddressBuffer;
param outBuf : RWStructuredBuffer<float>;

func readWord(b : ByteAddressBuffer, offset : uint) -> uint
{
    return b.Load(offset);
}

func readFloat2(b : ByteAddressBuffer, offset : uint) -> float2
{
    return b.Load<float2>(offset);
}

[noinline]
func readWordNoInline(b : ByteAddressBuffer, offset : uint) -> uint
{
    return b.Load(offset);
}

[noinline]
func writeWord(b : RWByteAddressBuffer, offset : uint, value : uint)
{
    b.Store(offset, value);
}

func readTexAndWord(t : Texture2D<float4>, b : ByteAddressBuffer)
{
    var w : float; var h : float;
    t.GetDimensions(w, h);
    var i : uint = b.Load(0);
    outBuf[0] = w + h + float(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint)
{
    var heapBuf : ByteAddressBuffer = ResourceDescriptorHeap[tid];
    var i : uint = readWord(heapBuf, tid * 4);
    var v : float2 = buf.Load<float2>(tid * 8);
    outBuf[0] = v.x + v.y + float(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point mainSwapped([SystemValue("DispatchThreadID")] tid : uint)
{
    // Mirror of `main`: the heap-passed parameter loads the vector type while the global
    // buffer loads a scalar, so the parameter's legalized type must not leak into `buf`.
    var heapBuf : ByteAddressBuffer = ResourceDescriptorHeap[tid];
    var v : float2 = readFloat2(heapBuf, tid * 8);
    var i : uint = buf.Load(tid * 4);
    outBuf[0] = v.x + v.y + float(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point mainHeapHelpers([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Two helpers, both fed directly from the descriptor heap, loading at
    // different element types. Neither ByteAddressBuffer parameter may survive
    // into byte-address-buffer legalization: each heap fetch specializes into
    // its callee and each load takes its own element-type view.
    var i : uint = readWord(ResourceDescriptorHeap[tid.x], 0);
    var v : float2 = readFloat2(ResourceDescriptorHeap[tid.y], 8);
    outBuf[0] = v.x + v.y + float(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point mainNoInline([SystemValue("DispatchThreadID")] tid : uint3)
{
    // A [noinline] helper keeps its function shape; specialization must still
    // rewrite its signature so the heap fetch happens inside the callee. The
    // global load at another element type makes the entry discriminate: a
    // broken compiler reuses the helper's uint view for it.
    var i : uint = readWordNoInline(ResourceDescriptorHeap[tid.x], 0);
    var v : float2 = buf.Load<float2>(0);
    outBuf[0] = v.x + v.y + float(i);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point mainRW([SystemValue("DispatchThreadID")] tid : uint3)
{
    // The store path and the writable kind: a heap-sourced RWByteAddressBuffer
    // stored through a [noinline] helper, next to a global RWByteAddressBuffer
    // storing at a different element type. Both must take their own
    // element-type views; the writable parameter must not survive into
    // legalization and retype `rwBuf`.
    writeWord(ResourceDescriptorHeap[tid.x], 0, tid.y);
    rwBuf.Store<float2>(tid.z * 8, float2(1.0, 2.0));
    outBuf[0] = float(tid.z);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point mainMixedSig([SystemValue("DispatchThreadID")] tid : uint3)
{
    // The mixed-signature shape: a heap-fetched texture and a heap-fetched
    // byte-address buffer passed to one helper. On this direct SPIR-V path both
    // parameters want specialization, and specialization is all-or-nothing, so
    // both fetches must be specializable or neither parameter survives into
    // byte-address legalization.
    readTexAndWord(ResourceDescriptorHeap[tid.x], ResourceDescriptorHeap[tid.y]);
    var v : float2 = buf.Load<float2>(0);
    outBuf[1] = v.x + v.y;
}

// The uint-element block is the view used by the heap-fetch callee; the
// float-element block is `buf`'s view at the accessed element type, which the
// broken compiler never produces (it reuses the uint view instead).
// CHECK: OpCapability DescriptorHeapEXT
// CHECK: %StructuredBuffer = OpTypeStruct %_runtimearr_uint
// CHECK: %StructuredBuffer_0 = OpTypeStruct %_runtimearr_float
// CHECK: OpAccessChain %_ptr_StorageBuffer_float %buf
// CHECK-NOT: ByteAddressBuffer

// SWAP: OpCapability DescriptorHeapEXT
// SWAP: %StructuredBuffer = OpTypeStruct %_runtimearr_float
// SWAP: %StructuredBuffer_0 = OpTypeStruct %_runtimearr_uint
// SWAP: OpAccessChain %_ptr_StorageBuffer_uint %buf
// SWAP-NOT: ByteAddressBuffer

// HELPERS: OpCapability DescriptorHeapEXT
// HELPERS: %StructuredBuffer = OpTypeStruct %_runtimearr_uint
// HELPERS: %StructuredBuffer_0 = OpTypeStruct %_runtimearr_float
// HELPERS-NOT: ByteAddressBuffer

// NOINLINE: OpCapability DescriptorHeapEXT
// NOINLINE: %StructuredBuffer = OpTypeStruct %_runtimearr_uint
// NOINLINE: %StructuredBuffer_0 = OpTypeStruct %_runtimearr_v2float
// NOINLINE: OpAccessChain %_ptr_StorageBuffer_v2float %buf
// NOINLINE-NOT: ByteAddressBuffer

// RW: OpCapability DescriptorHeapEXT
// RW: %RWStructuredBuffer = OpTypeStruct %_runtimearr_uint
// RW: OpAccessChain %_ptr_StorageBuffer_float %rwBuf
// RW-NOT: ByteAddressBuffer

// MIXED: OpCapability DescriptorHeapEXT
// MIXED: %StructuredBuffer = OpTypeStruct %_runtimearr_uint
// MIXED: %StructuredBuffer_0 = OpTypeStruct %_runtimearr_v2float
// MIXED: OpAccessChain %_ptr_StorageBuffer_v2float %buf
// MIXED-NOT: ByteAddressBuffer
