// `uniform` entry-point parameters of read-only buffer types are emitted as `const device`
// pointers on Metal, like global ones (#14154). Writable ones stay pointers to mutable memory.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

// CHECK-DAG: {{\[\[}}kernel{{\]\]}} void computeMain
// CHECK-DAG: const float device* entryPointParams_extra_{{[0-9]+}} {{\[\[}}buffer(
// CHECK-DAG: const uint32_t device* entryPointParams_extraRaw_{{[0-9]+}} {{\[\[}}buffer(
// CHECK-DAG: {{[(,] }}float device* entryPointParams_result_{{[0-9]+}} {{\[\[}}buffer(

//TEST_INPUT:ubuffer(data=[0.5 0.25], stride=4):name=extra
//TEST_INPUT:ubuffer(data=[9 10]):name=extraRaw
//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=result

// BUFFER: 9.5
// BUFFER-NEXT: 10.25

[numthreads(2, 1, 1)]
[shader("compute")]
entry_point computeMain(
    [SystemValue("GroupIndex")] tid : uint,
    @Uniform extra : StructuredBuffer<float>,
    @Uniform extraRaw : ByteAddressBuffer,
    @Uniform result : RWStructuredBuffer<float>)
{
    result[tid] = extra[tid] + float(extraRaw.Load(tid * 4));
}
