//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// A variable states its rate with a modifier such as `@Compile`, and a parameter of the
// program is declared with `param`. The test checks what the variables of each rate
// become in the SPIR-V of a compute entry point that uses them.
//
// The two `@Strand` variables are the exception. The SPIR-V of this entry point has no
// instruction of their own for them, so the test establishes only that the compiler
// accepts the rate on a variable of a module and on a `static` variable of a function.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

// A specialization constant is an `OpSpecConstant`.
// CHECK-DAG: %factor = OpSpecConstant %int 2

// A variable that the strands of a group share is a variable of the storage class
// `Workgroup`.
// CHECK-DAG: %sharedValues = OpVariable %{{.*}} Workgroup

// A `param` of an ordinary type is a member of the block of uniform parameters, and a
// `param` of a buffer type is a variable of its own.
// CHECK-DAG: OpMemberName %GlobalParams_std140 0 "scale"
// CHECK-DAG: %outputBuffer = OpVariable %{{.*}} StorageBuffer

// A compile-time constant can be the length of an array type.
// CHECK-DAG: %_arr_int_int_4 = OpTypeArray %int %int_4

// A link-time constant is read as a compile-time constant, so the use of `kDoubleCount`
// is a use of the constant 8.
// CHECK-DAG: OpIAdd %int %{{.*}} %int_8

// A compile-time constant that is a member of a type is a constant as well: the use of
// `kLimit` is a use of the constant 100.
// CHECK-DAG: SMin %{{.*}} %int_100

param outputBuffer : RWStructuredBuffer<int>;
param scale : int;
@Specialize param factor : int = 2;
@Compile let kCount : int = 4;
@Link let kDoubleCount : int = kCount * 2;
@Strand var callCount : int = 0;
@Group var sharedValues : int[kCount];

struct Accumulator
{
    var total : int;
    static @Compile let kLimit : int = 100;

    [mutating]
    func add(value : int)
    {
        total = min(total + value, kLimit);
    }
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] threadID : uint3,
    [SystemValue("GroupIndex")] groupIndex : uint)
{
    static @Strand var entryCount : int = 0;
    entryCount += 1;
    callCount += 1;
    sharedValues[groupIndex] = int(threadID.x);

    var accumulator : Accumulator;
    accumulator.total = 0;
    accumulator.add(sharedValues[groupIndex] * factor + kDoubleCount);
    outputBuffer[threadID.x] = accumulator.total * scale + callCount + entryCount;
}
