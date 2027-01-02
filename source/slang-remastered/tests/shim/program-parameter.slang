// The shim describes a program parameter to the rest of the compiler as a shader
// parameter of the module, and the compiler warns about nothing in this file. The CTest
// test `slangc-remastered-compiles-program-parameter`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file with every
// warning as an error, and expects the entry point in the SPIR-V that results.

param values : RWStructuredBuffer<Int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : Vector<UInt, 3>)
{
    values[threadID.x] = 1;
}
