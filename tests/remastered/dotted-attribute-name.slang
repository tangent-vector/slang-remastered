//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute

// The parts of the name of an attribute are separated by `.`, as in `[vk.binding(3, 2)]`.
// The test checks that the attribute gives a program parameter its binding and its set.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

// CHECK-DAG: OpDecorate %values Binding 3
// CHECK-DAG: OpDecorate %values DescriptorSet 2

[vk.binding(3, 2)]
param values : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    values[0] = 1;
}
