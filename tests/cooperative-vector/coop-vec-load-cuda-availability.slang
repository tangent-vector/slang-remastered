// Compile-smoke of the three buffer overloads whose declared [require]s gained
// the optix_coopvec alternative: plain CUDA still compiles them through the
// cooperative_vector alternative, and each overload is exercised so a future
// narrowing of the union into a conjunction shows up here.
//TEST:SIMPLE: -target spirv -stage compute -entry computeMain -o coop-vec-load-cuda-availability.cuda.cpp

param rwbab : RWByteAddressBuffer;
param bab : ByteAddressBuffer;
@Group var gsData : float[16];

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain()
{
    var v0 : CoopVec<float, 16> = coopVecLoad<16, float>(rwbab, 0);
    var v1 : CoopVec<float, 16> = coopVecLoad<16, float>(bab, 0);
    var v2 : CoopVec<float, 16> = coopVecLoadGroupshared<16, float, 16>(gsData, 0);
}
