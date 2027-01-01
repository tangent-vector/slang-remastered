// The zero-argument abort() requires cpp_hlsl, so calling it from an entry point compiled for any
// other target reports E36107. (The variadic abort(format, ...) is the GLSL/SPIR-V form; see
// abort-unsupported-target.slang.)

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -entry computeMain -stage compute

param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x > 100)
    {
        abort();
    }
    outputBuffer[0] = 1;
}

// Only the capability error: no attempt to parse an `abort` intrinsic snippet (E29000).
//CHECK-NOT: E29000
//CHECK: E36107
//CHECK-NOT: E29000
