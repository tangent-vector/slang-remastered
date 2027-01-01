//TEST:SIMPLE(diag=CHECK, non-exhaustive): -experimental-feature

// Verify that builtin scalar numeric constraints exclude Boolean and user-defined values.

// CHECK: type argument 'bool' does not conform to the required interface
// CHECK: type argument 'CustomNumeric' does not conform to the required interface

import slang.numerics;

func requireBuiltinScalarNumeric<T : IBuiltinScalarNumeric>()
{}

struct CustomNumeric : IScalarNumeric, INumericExtrema
{
    var value : int;

    typealias Scalar = This;
    typealias Mask = bool;

    init<TSource : IBuiltinScalarIntegerType>(value : TSource)
    {
        this.value = __intCast<int>(value);
    }

    static func fromScalar(value : This) -> This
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

    func minimum(other : This) -> This
    {
        return This(min(value, other.value));
    }

    func maximum(other : This) -> This
    {
        return This(max(value, other.value));
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    requireBuiltinScalarNumeric<bool>();
    requireBuiltinScalarNumeric<CustomNumeric>();
}
