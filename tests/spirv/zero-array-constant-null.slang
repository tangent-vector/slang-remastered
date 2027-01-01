//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute

// A zero array is emitted as one `OpConstantNull`. Listing its elements would need one operand per
// element, and a composite of 70000 constituents does not fit the 16-bit word count of a SPIR-V
// instruction. The two-dimensional array checks that a zero row makes the whole array zero.

@Strand var table : uint[70000] = uint[70000]();
@Strand var grid : uint2[128][128] = uint2[128][128]();

param result : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    table[tid.x % 70000] = tid.y;
    grid[tid.x & 127][tid.y & 127] = tid.xy;
    result[tid.x] = table[(tid.x + 1) % 70000] + grid[tid.y & 127][tid.x & 127].y;
}

// CHECK-NOT: OpConstantComposite %_arr_
// CHECK-DAG: OpConstantNull %_arr_uint_int_70000
// CHECK-DAG: OpConstantNull %_arr__arr_v2uint_int_128_int_128
// CHECK-NOT: OpConstantComposite %_arr_
