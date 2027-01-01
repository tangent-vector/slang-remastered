//TEST:SIMPLE(filecheck=IR): -no-codegen -dump-ir -g0
//TEST:SIMPLE(filecheck=IR): -no-codegen -dump-ir -g1
//TEST:SIMPLE(filecheck=IR): -no-codegen -dump-ir -g2
//TEST:COMPILE(id=compile): tests/ir/artificial-constructor.slang -g0 -o tests/ir/artificial-constructor.slang-module
//TEST:SIMPLE_EX(filecheck=IR, wait=compile): tests/ir/artificial-constructor.slang-module -entry main -stage compute -target spirv-asm -g0 -O0 -dump-ir -validate-ir

// Check that generated constructors carry an artificial decoration on their IR function at
// every debug level and that module serialization preserves it without debug records.
// Check that user-written constructors have no artificial decoration.
//IR-LABEL: [nameHint("Generated.$init")]
//IR-NEXT: [Artificial]
//IR-NEXT: func
//IR-LABEL: [nameHint("Authored.$init")]
//IR-NEXT: func

struct Generated
{
    var value : int;
}

struct Authored
{
    var value : int;

    init(input : int)
    {
        value = input;
    }
}

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var generated : Generated = Generated(int(tid.x));
    var authored : Authored = Authored(generated.value + 1);
    outputBuffer[tid.x] = authored.value;
}
