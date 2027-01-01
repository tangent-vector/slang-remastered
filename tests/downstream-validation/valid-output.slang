// `-validate-with-downstream-compiler` makes `slangc` run the downstream compiler or validator for
// the target on the emitted code. Valid code passes. slang-test removes the option from a `SIMPLE`
// test when the machine does not have the tool for the target, so this test also passes on a
// machine without the tool.

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry computeMain -stage compute -validate-with-downstream-compiler

//SPIRV: OpEntryPoint GLCompute %computeMain "main"
//GLSL: void main()
//HLSL: void computeMain(
//WGSL: fn computeMain(
//METAL: void computeMain(
//CUDA: __global__ void computeMain(
//CPP: void computeMain_Thread(
//LLVM: define

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = 1.0;
}
