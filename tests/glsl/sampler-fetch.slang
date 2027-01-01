//TEST:SIMPLE(filecheck=SPV): -target spirv -stage compute -entry testMain

// We shouldn't be using GL_EXT_samplerless_texture_functions extension.
// CHECK-NOT: GL_EXT_samplerless_texture_functions

// SPV: OpImageFetch

param sampler : Sampler2D;

param outputBuffer : RWStructuredBuffer<float4>;

[shader("compute")]
[NumThreads(1,1,1)]
entry_point testMain()
{
    var w : uint; var h : uint; var l : uint;
    sampler.GetDimensions(0, w, h, l);
    var result = sampler.Load(int3(1,1,1), int2(1,2));
    outputBuffer[0] = result + float(w);
}