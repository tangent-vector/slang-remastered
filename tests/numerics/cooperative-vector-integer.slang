//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-render-feature cooperative-vector -output-using-type -Xslang -experimental-feature

// CHECK: type: int32_t
// CHECK-NEXT: 3
// CHECK-NEXT: 4
// CHECK-NEXT: -13
// CHECK-NEXT: 15
// CHECK-NEXT: 4
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// CHECK-NEXT: 14
// CHECK-NEXT: 20
// CHECK-NEXT: 6
// CHECK-NEXT: 9

// The last four entries are the selected signed components followed by the unsigned components.
// CHECK-NEXT: {{^}}7{{$}}
// CHECK-NEXT: {{^}}4{{$}}
// CHECK-NEXT: {{^}}3{{$}}
// CHECK-NEXT: {{^}}8{{$}}

//TEST_INPUT:ubuffer(count=16, stride=4):out,name=outputBuffer
import slang.numerics;

param outputBuffer : RWStructuredBuffer<int>;

func chooseComponents<T : INumericShapedType>(condition : T.Mask, ifTrue : T, ifFalse : T) -> T
{
    return select(condition, ifTrue, ifFalse);
}

func integerArithmetic<T : IIntegerType>(left : T, right : T) -> T
{
    return left / right + left % right;
}

func integerBitwise<T : IIntegerType>(left : T, right : T) -> T
{
    return (left & right) | (left ^ ~right);
}

func integerShift<T : IIntegerType>(value : T, left : T.ShiftAmount, right : T.ShiftAmount) -> T
{
    var value : T = value;
    value <<= left;
    return value >> right;
}

func signedIntegerAbsolute<T : ISignedIntegerType>(value : T) -> T
{
    return value.absoluteValue();
}

func unsignedIntegerIdentity<T : IUnsignedIntegerType>(value : T) -> T
{
    return value;
}

func integerLessThan<T : IIntegerType>(left : T, right : T) -> T.Mask
{
    return left < right;
}

func constructFromBuiltinInteger<T : INumeric, TSource : IBuiltinScalarIntegerType>(value : TSource) -> T
{
    return T(value);
}

func clampInteger<T : INumericExtrema>(value : T, lower : T, upper : T) -> T
{
    return clamp(value, lower, upper);
}

func storeMask<T : IIntegerType>(left : T, right : T, offset : uint)
{
    var equalMask : T.Mask = left == right;
    var orderedMask : T.Mask = left <= right;
    outputBuffer[offset] = int(equalMask.any());
    outputBuffer[offset + 1] = int(orderedMask.all());
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var left : CoopVec<int, 2> = CoopVec<int, 2>(7, 10);
    var right : CoopVec<int, 2> = CoopVec<int, 2>(3, 4);
    var unsignedValue : CoopVec<uint, 2> = CoopVec<uint, 2>(15, 8);
    var constructed : CoopVec<int, 2> = constructFromBuiltinInteger<CoopVec<int, 2>>(int8_t(2));

    let arithmetic = integerArithmetic(left, right);
    let bitwise = integerBitwise(unsignedValue, CoopVec<uint, 2>(3, 1));
    let absoluteValue = signedIntegerAbsolute(CoopVec<int, 2>(-4, 5));
    let shifted = integerShift(left, CoopVec<int, 2>(1, 2), CoopVec<int, 2>(0, 1));
    let unsignedResult = unsignedIntegerIdentity(unsignedValue);

    outputBuffer[0] = arithmetic[0] + constructed[0] - 2;
    outputBuffer[1] = arithmetic[1];
    outputBuffer[2] = int(bitwise[0]);
    outputBuffer[3] = int(unsignedResult[0]);
    outputBuffer[4] = absoluteValue[0];
    storeMask(left, CoopVec<int, 2>(7, 11), 5);
    outputBuffer[7] = int(integerLessThan(left, right)[0]);
    outputBuffer[8] = shifted[0];
    outputBuffer[9] = shifted[1];
    let bounded = clampInteger(left, CoopVec<int, 2>(4, 4), CoopVec<int, 2>(6, 9));
    outputBuffer[10] = bounded[0];
    outputBuffer[11] = bounded[1];

    // Each cooperative-vector representation uses an ordinary Boolean vector as its mask.
    let selectedSigned = chooseComponents(bool2(true, false), left, right);
    let selectedUnsigned = chooseComponents(
        bool2(false, true), unsignedValue, CoopVec<uint, 2>(3, 1));
    outputBuffer[12] = selectedSigned[0];
    outputBuffer[13] = selectedSigned[1];
    outputBuffer[14] = int(selectedUnsigned[0]);
    outputBuffer[15] = int(selectedUnsigned[1]);
}
