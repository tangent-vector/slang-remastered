// serialized-module-test.slang

// A test to try out the basics of module
// serialization.

//TEST:COMPILE(id=compile): tests/serialization/serialized-module.slang -o tests/serialization/serialized-module.slang-module
//TEST:SIMPLE(filecheck=SPIRV, wait=compile): tests/serialization/serialized-module.slang-module -target spirv -entry computeMain -stage compute

//import serialized_module;

// This is fragile - needs match the definition in serialized_module
import serialized_module_shared;

extern int foo(Thing thing);

// The entry point compiles only when `foo` resolves to its definition in the serialized module.
// That definition holds the only subtraction of the program.
//
// SPIRV: OpEntryPoint GLCompute
// SPIRV: OpISub

RWStructuredBuffer<int> outputBuffer;

[numthreads(4, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    Thing thing;

    int index = (int)dispatchThreadID.x;

    thing.a = index;
    thing.b = -index;

    outputBuffer[index] = foo(thing);
}
