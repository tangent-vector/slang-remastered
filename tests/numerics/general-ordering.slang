// General equality, ordering, numerical-extrema, and real-ordering-function contracts do not
// require numeric arithmetic or a Scalar and Mask. Application types can use these operations
// without claiming unrelated numeric capabilities.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -experimental-feature
//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -o numeric-interfaces-general-ordering.spv -experimental-feature

// CHECK: type: int32_t
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 5
// CHECK-NEXT: 0
// CHECK-NEXT: 4
// CHECK-NEXT: 7
// CHECK-NEXT: 8
// CHECK-NEXT: 2
// CHECK-NEXT: 2
// CHECK-NEXT: -2
// CHECK-NEXT: 7
// CHECK-NEXT: 0
// CHECK-NEXT: 4
// CHECK-NEXT: 7
// CHECK-NEXT: 2

import slang.numerics;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct NotificationKind : IPartiallyOrdered
{
    var interruptionPriority : int;

    func isEqualTo(other : This) -> bool
    {
        return interruptionPriority == other.interruptionPriority;
    }

    func isLessThan(other : This) -> bool
    {
        return interruptionPriority < other.interruptionPriority;
    }

    func isLessThanOrEqualTo(other : This) -> bool
    {
        return interruptionPriority <= other.interruptionPriority;
    }
}

struct ExtremaOnly : INumericExtrema
{
    var value : int;

    func minimum(other : This) -> This
    {
        return This(value < other.value ? value : other.value);
    }

    func maximum(other : This) -> This
    {
        return This(value > other.value ? value : other.value);
    }
}

func canInterrupt<T : IPartiallyOrdered>(incoming : T, active : T) -> bool
{
    return incoming >= active;
}

func representsSameKind<T : IEquatable>(left : T, right : T) -> bool
{
    return left == right;
}

func boundedMedian<T : INumericExtrema>(x : T, y : T, z : T) -> T
{
    return clamp(median3(x, y, z), min(x, y), max(y, z));
}

func bound<T : INumericExtrema>(value : T, lower : T, upper : T) -> T
{
    return clamp(value, lower, upper);
}

func threeWayMinimum<T : INumericExtrema>(x : T, y : T, z : T) -> T
{
    return min3(x, y, z);
}

func threeWayMaximum<T : INumericExtrema>(x : T, y : T, z : T) -> T
{
    return max3(x, y, z);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ordinary : NotificationKind = NotificationKind(1);
    var urgent : NotificationKind = NotificationKind(3);
    outputBuffer[0] = int(canInterrupt(urgent, ordinary));
    outputBuffer[1] = int(representsSameKind(ordinary, ordinary));
    var bounded : ExtremaOnly = boundedMedian(ExtremaOnly(1), ExtremaOnly(3), ExtremaOnly(2));
    outputBuffer[2] = bounded.value;
    outputBuffer[3] = bound(8, 0, 5);
    var boundedInteger : int3 = bound(int3(-2, 4, 9), int3(0, 1, 2), int3(3, 5, 7));
    outputBuffer[4] = boundedInteger.x;
    outputBuffer[5] = boundedInteger.y;
    outputBuffer[6] = boundedInteger.z;

    var boundedUnsigned : uint3 = bound(uint3(10, 1, 0), uint3(2, 2, 2), uint3(8, 8, 8));
    outputBuffer[7] = int(boundedUnsigned.x);
    outputBuffer[8] = int(boundedUnsigned.y);
    outputBuffer[9] = int(boundedUnsigned.z);
    outputBuffer[10] = threeWayMinimum(7, -2, 4);
    outputBuffer[11] = threeWayMaximum(7, -2, 4);

    var boundedIntegerMatrix : matrix<int, 2, 2, MatrixLayoutMode.RowMajor> = bound(
        matrix<int, 2, 2, MatrixLayoutMode.RowMajor>(-2, 4, 9, 1),
        matrix<int, 2, 2, MatrixLayoutMode.RowMajor>(0, 1, 2, 2),
        matrix<int, 2, 2, MatrixLayoutMode.RowMajor>(3, 5, 7, 6));
    outputBuffer[12] = boundedIntegerMatrix[0][0];
    outputBuffer[13] = boundedIntegerMatrix[0][1];
    outputBuffer[14] = boundedIntegerMatrix[1][0];
    outputBuffer[15] = boundedIntegerMatrix[1][1];
}
