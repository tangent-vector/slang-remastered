// Verify that floating-point cooperative vectors compose the base fractional, elementary,
// component-wise ordering, and real-ordering capabilities.

//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -experimental-feature -o cooperative-vector-floating-point.cpp

import slang.numerics;

param outputBuffer : RWStructuredBuffer<float>;

func realCurve<T : IReal>(value : T, other : T) -> T
{
    return min(sin(value) + exp(value) + sqrt(value), other);
}

func chooseComponents<T : INumericShapedType>(condition : T.Mask, ifTrue : T, ifFalse : T) -> T
{
    return select(condition, ifTrue, ifFalse);
}

func allLessThan<T : IComponentwiseOrdered>(left : T, right : T) -> bool
{
    return all(left < right);
}

func constructFromBuiltinFloatingPoint<
    T : IFractional,
    TSource : IBuiltinScalarFloatingPointType>(value : TSource) -> T
{
    return T(value);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var value : CoopVec<float, 4> = constructFromBuiltinFloatingPoint<CoopVec<float, 4>>(half(0.5));
    var result : CoopVec<float, 4> = realCurve(value, CoopVec<float, 4>(4.0));
    var ordered : bool = allLessThan(value, CoopVec<float, 4>(1.0));

    // The compilation test uses one component from each input so both mask choices reach the store.
    let selected = chooseComponents(bool4(true, false, true, false), result, value);
    outputBuffer[0] = selected[0] + selected[1] + float(ordered);
}
