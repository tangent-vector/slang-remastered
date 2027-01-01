// Regression test for #14184: Negating a scalar uint in WGSL must emit `(u32(0) - x)`
// because WGSL has no unary `-` operator for unsigned types.
// Signed integer and floating-point negations must continue emitting native `-`.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// WGSL-DAG: (u32(0) - {{.*}})
// WGSL-DAG: (vec2<u32>(0) - {{.*}})
// WGSL-NOT: (i32(0) -
// WGSL-NOT: (f32(0) -

// TINT: OpEntryPoint

// CHECK: type: uint32_t
// CHECK-NEXT: 4294967291
// CHECK-NEXT: 4294967286
// CHECK-NEXT: type: int32_t
// CHECK-NEXT: -5
// CHECK-NEXT: type: float
// CHECK-NEXT: -7.000000

//TEST_INPUT:ubuffer(data=[5 10], stride=4):name=inputU
param inputU : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[5], stride=4):name=inputI
param inputI : StructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[7.0], stride=4):name=inputF
param inputF : StructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBufferI
param outputBufferI : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0.0], stride=4):out,name=outputBufferF
param outputBufferF : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var u : uint = inputU[0];
    outputBuffer[0] = -u;

    var u2 : uint2 = uint2(inputU[0], inputU[1]);
    var negU2 : uint2 = -u2;
    outputBuffer[1] = negU2.y;

    var i : int = inputI[0];
    outputBufferI[0] = -i;

    var f : float = inputF[0];
    outputBufferF[0] = -f;
}
