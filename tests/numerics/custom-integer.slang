// Verify that user-defined scalar and shaped integer types can conform to the public integer
// interfaces and use the corresponding generic operators.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3000: unrecognized identifier 'uint64_t'
//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -o numeric-interfaces-custom-integer.spv -experimental-feature

// CHECK: type: int32_t
// CHECK-NEXT: 44

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer

import slang.numerics;

param outputBuffer : RWStructuredBuffer<int>;

struct WrappedInt : IScalarSignedIntegerType
{
    var value : int;

    typealias Scalar = WrappedInt;
    typealias Mask = bool;
    typealias ShiftAmount = int;

    init<TSource : IBuiltinScalarIntegerType>(value : TSource)
    {
        this.value = __intCast<int>(value);
    }

    static func fromScalar(value : Scalar) -> This
    {
        return value;
    }

    static func selectComponents(condition : Mask, ifTrue : This, ifFalse : This) -> This
    {
        return condition ? ifTrue : ifFalse;
    }

    static func zero() -> This
    {
        return This(0);
    }

    static func one() -> This
    {
        return This(1);
    }

    func isEqualTo(other : This) -> bool
    {
        return value == other.value;
    }

    func isLessThan(other : This) -> bool
    {
        return value < other.value;
    }

    func isLessThanOrEqualTo(other : This) -> bool
    {
        return value <= other.value;
    }

    func plus(other : This) -> This
    {
        return This(value + other.value);
    }

    func minus(other : This) -> This
    {
        return This(value - other.value);
    }

    func multipliedBy(other : This) -> This
    {
        return This(value * other.value);
    }

    func negated() -> This
    {
        return This(-value);
    }

    func absoluteValue() -> This
    {
        return This(abs(value));
    }

    func quotientWhenDividedBy(divisor : This) -> This
    {
        return This(value / divisor.value);
    }

    func remainderWhenDividedBy(divisor : This) -> This
    {
        return This(value % divisor.value);
    }

    func bitwiseAnd(other : This) -> This
    {
        return This(value & other.value);
    }

    func bitwiseOr(other : This) -> This
    {
        return This(value | other.value);
    }

    func bitwiseXor(other : This) -> This
    {
        return This(value ^ other.value);
    }

    func bitwiseNot() -> This
    {
        return This(~value);
    }

    func shiftedLeftBy(amount : ShiftAmount) -> This
    {
        return This(value << amount);
    }

    func shiftedRightBy(amount : ShiftAmount) -> This
    {
        return This(value >> amount);
    }
}

struct SignedIntegerPair<T : IScalarSignedIntegerType> : ISignedIntegerType
{
    var x : T;
    var y : T;

    typealias Scalar = T;
    typealias Mask = vector<bool, 2>;
    typealias ShiftAmount = vector<int, 2>;

    init<TSource : IBuiltinScalarIntegerType>(value : TSource)
    {
        let scalar = T(value);
        x = scalar;
        y = scalar;
    }

    init(x : T, y : T)
    {
        this.x = x;
        this.y = y;
    }

    static func fromScalar(value : Scalar) -> This
    {
        return This(value, value);
    }

    static func selectComponents(condition : Mask, ifTrue : This, ifFalse : This) -> This
    {
        return This(condition.x ? ifTrue.x : ifFalse.x,
            condition.y ? ifTrue.y : ifFalse.y);
    }

    static func zero() -> This
    {
        return fromScalar(Scalar.zero());
    }

    static func one() -> This
    {
        return fromScalar(Scalar.one());
    }

    func isEqualTo(other : This) -> Mask
    {
        return Mask(x == other.x, y == other.y);
    }

    func isLessThan(other : This) -> Mask
    {
        return Mask(x < other.x, y < other.y);
    }

    func isLessThanOrEqualTo(other : This) -> Mask
    {
        return Mask(x <= other.x, y <= other.y);
    }

    func plus(other : This) -> This
    {
        return This(x + other.x, y + other.y);
    }

    func minus(other : This) -> This
    {
        return This(x - other.x, y - other.y);
    }

    func multipliedBy(other : This) -> This
    {
        return This(x * other.x, y * other.y);
    }

    func negated() -> This
    {
        return This(-x, -y);
    }

    func absoluteValue() -> This
    {
        return This(abs(x), abs(y));
    }

    func quotientWhenDividedBy(divisor : This) -> This
    {
        return This(x / divisor.x, y / divisor.y);
    }

    func remainderWhenDividedBy(divisor : This) -> This
    {
        return This(x % divisor.x, y % divisor.y);
    }

    func bitwiseAnd(other : This) -> This
    {
        return This(x & other.x, y & other.y);
    }

    func bitwiseOr(other : This) -> This
    {
        return This(x | other.x, y | other.y);
    }

    func bitwiseXor(other : This) -> This
    {
        return This(x ^ other.x, y ^ other.y);
    }

    func bitwiseNot() -> This
    {
        return This(~x, ~y);
    }

    func shiftedLeftBy(amount : ShiftAmount) -> This
    {
        return This(x.shiftedLeftBy(T.ShiftAmount(amount.x)),
            y.shiftedLeftBy(T.ShiftAmount(amount.y)),);
    }

    func shiftedRightBy(amount : ShiftAmount) -> This
    {
        return This(x.shiftedRightBy(T.ShiftAmount(amount.x)),
            y.shiftedRightBy(T.ShiftAmount(amount.y)),);
    }
}

func integerCurve<T : IIntegerType>(left : T, right : T) -> T
{
    var one : T = T.one();
    return (left / right + left % right) ^ ((left & right) | ~one);
}

func integerCompoundCurve<T : IIntegerType>(left : T, right : T) -> T
{
    var left : T = left;
    left += right;
    left -= right;
    left *= right;
    left /= right;
    left %= right;
    left &= right;
    left |= right;
    left ^= right;
    return left;
}

func integerIncrementCurve<T : IIntegerType>(value : T) -> T
{
    var value : T = value;
    var result : T = +value;
    result += ++value;
    result += value++;
    result += --value;
    result += value--;
    return result;
}

func integerShiftCurve<T : IIntegerType>(value : T, left : T.ShiftAmount, right : T.ShiftAmount) -> T
{
    var value : T = value;
    value <<= left;
    return value >> right;
}

func constructFromBuiltinInteger<T : INumeric, TSource : IBuiltinScalarIntegerType>(value : TSource) -> T
{
    return T(value);
}

func orderedMask<T : IIntegerType>(left : T, right : T) -> T.Mask
{
    return left <= right;
}

func absoluteInteger<T : ISignedIntegerType>(value : T) -> T
{
    return abs(value);
}

func scalarIdentity<T : IScalarSignedIntegerType>(value : T) -> T
{
    return value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var scalar : WrappedInt = scalarIdentity(integerCurve(
        constructFromBuiltinInteger<WrappedInt>(int8_t(7)), WrappedInt(3)));

    var left : SignedIntegerPair<WrappedInt> = SignedIntegerPair<WrappedInt>(WrappedInt(-7), WrappedInt(10));
    var right : SignedIntegerPair<WrappedInt> = SignedIntegerPair<WrappedInt>(WrappedInt(3), WrappedInt(4));
    let shaped = integerCurve(left, right);
    let compound = integerCompoundCurve(left, right);
    let incremented = integerIncrementCurve(left);
    let shifted = integerShiftCurve(left, int2(1, 2), int2(0, 1));
    let magnitude = absoluteInteger(left);
    let mask = orderedMask(left, right);
    let wideConstructed = constructFromBuiltinInteger<SignedIntegerPair<WrappedInt>>(uint64_t(5));

    outputBuffer[0] = scalar.value + shaped.x.value + shaped.y.value + compound.x.value +
        compound.y.value + incremented.x.value + incremented.y.value + magnitude.x.value +
        magnitude.y.value + shifted.x.value + shifted.y.value + int(mask.any()) +
        int(mask.all()) + wideConstructed.x.value;
}
