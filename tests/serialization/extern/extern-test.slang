// extern-test.slang

//TEST:COMPILE(id=compile1): -no-codegen tests/serialization/extern/module-a.slang -o tests/serialization/extern/module-a.slang-lib
//TEST:COMPILE(id=compile2): -no-codegen tests/serialization/extern/module-b.slang -o tests/serialization/extern/module-b.slang-lib
//TEST:SIMPLE(filecheck=SPIRV, wait=compile1+compile2): tests/serialization/extern/module-a.slang-lib tests/serialization/extern/module-b.slang-lib -target spirv -entry computeMain -stage compute

RWStructuredBuffer<int> outputBuffer;

// Declare the type exists
extern struct Thing {};
// A mechanism to make a Thing without knowing the specific fields.
extern Thing makeThing(int a, int b);

extern int doSomething(Thing a, Thing b);

// The entry point compiles only when each `extern` declaration resolves to its definition in
// one of the two libraries. The entry point itself multiplies once, and so does the function
// `foo` of the first library, which `doSomething` of the second library calls.
//
// SPIRV: OpEntryPoint GLCompute
// SPIRV: OpIMul
// SPIRV: OpIMul

[numthreads(4, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    int index = int(dispatchThreadID.x);

    Thing a = makeThing(index + 1, index + 2);
    Thing b = makeThing(-index , index * 2);

    outputBuffer[index] = doSomething(a, b);
}