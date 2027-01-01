// https://github.com/shader-slang/slang/issues/12265
// An atomic on a `RWByteAddressBuffer` passed into a helper must not change the element indexing of
// ordinary `Load`/`Store` on that same buffer: byte offset 12 must read element 3 (value 103).

// CUDA keeps a native byte-address buffer (translateToStructuredBufferOps == false) and exercises
// the fixed path at runtime; Vulkan translates to structured buffers and was already correct.
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// The C++/CPU target cannot run `InterlockedAdd` at runtime (it is capability-gated off the CPU
// target), so lock the emitted C++ shape statically instead: the global buffer must stay a
// `RWByteAddressBuffer` (not be flipped to `RWStructuredBuffer`), and the atomic must take a local
// `.asStructuredBuffer<...>()` view. `-ignore-capabilities` lets the atomic lower for inspection.

//TEST_INPUT:ubuffer(data=[100 101 102 103 104 105 106 107], stride=4):name=inputBuffer
param inputBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// Passing `buf` by value forces the byte-address-buffer legalization to take its `IRParam`
// path for the atomic; that path must not disturb the byte-address `Load` above.
func incrementAtomic(buf : RWByteAddressBuffer, offset : uint, value : uint)
{
    var previous : uint;
    buf.InterlockedAdd(offset, value, previous);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    var loaded : uint = inputBuffer.Load(12);
    incrementAtomic(inputBuffer, 0, 1u);
    outputBuffer[0] = loaded;
}

// CHECK: 103

// The global stays a byte-address buffer and the atomic uses a local structured-buffer view.
// CPP: RWByteAddressBuffer {{[A-Za-z0-9_]+}};
// CPP: asStructuredBuffer<
