//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -g2 -O0

//TEST:COMPILE(id=compile): tests/spirv/debug-info-artificial-generics.slang -g2 -o tests/spirv/debug-info-artificial-generics.slang-module
//TEST:SIMPLE_EX(filecheck=CHECK, wait=compile): tests/spirv/debug-info-artificial-generics.slang-module -entry main -stage compute -target spirv-asm -g2 -O0 -validate-ir

// Check that specialization and module serialization preserve both constructors' artificial
// decorations, which become FlagArtificial in SPIR-V.
//CHECK-DAG: [[BOX:%[0-9]+]] = OpString "Box.$init"
//CHECK: [[ARTIFICIAL:%[a-zA-Z0-9_]+]] = OpConstant %uint 32
//CHECK-COUNT-2: DebugFunction [[BOX]] {{.*}} [[BOX]] [[ARTIFICIAL]]
//CHECK-NOT: DebugFunction [[BOX]]

struct Box<T>
{
    var value : T;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var first : Box<float> = Box<float>(float(tid.x));
    var second : Box<uint> = Box<uint>(2u);
    outputBuffer[tid.x] = first.value + float(second.value);
}
