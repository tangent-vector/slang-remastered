// struct-default-init.slang
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3694: race condition writing to shared resource detected, consider making this write conditional.
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry computeMain -stage compute

// HLSL: computeMain
// GLSL: main
// METAL: computeMain
// CPP: computeMain
// SPIRV: OpEntryPoint
// CUDA: computeMain

struct PowActivationEx : IDifferentiable
{
	var power : float;
}
param return_value : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(256, 1, 1)]
entry_point computeMain()
{
    var args : PowActivationEx;
	return_value[0] = args.power;
}
