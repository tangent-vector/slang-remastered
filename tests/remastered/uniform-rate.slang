//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// A parameter of an entry point that states the rate `@Uniform` is a uniform parameter of
// the entry point. The test checks that such a parameter becomes a member of the block
// that holds the uniform parameters of the entry point.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

// CHECK: OpMemberName %EntryPointParams_std430 0 "scale"

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(
    @Uniform scale : int,
    [SystemValue("DispatchThreadID")] threadID : uint3)
{
    outputBuffer[threadID.x] = int(threadID.x) * scale;
}
