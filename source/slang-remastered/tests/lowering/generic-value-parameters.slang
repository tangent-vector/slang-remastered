// generic-value-parameters.slang

//
// A generic declaration can have a value parameter, for which a use of the
// declaration states a compile-time value: an integer literal, or a value parameter
// that the use can name. This test lowers declarations with value parameters. The IR
// generic of such a declaration has an IR parameter of the type of the value
// parameter, and a `specialize` instruction states the value as its argument.
//

struct Fixed<let N : Int>
{
    var value : Int;

    // A value parameter is a value of its type in an expression.

    func size() -> Int
    {
        return N;
    }

    // The type `Fixed<N>` states the value parameter itself as the argument.

    func add(other: Fixed<N>) -> Int
    {
        return value + other.value + N;
    }
}

//
// A declaration can have type parameters and value parameters, in any order.
//

struct Slots<T, let Count : Int>
{
    var first : T;
    var rest : Fixed<Count>;
}

func getSize<let N : Int>(fixed: Fixed<N>) -> Int
{
    return fixed.size() + N;
}

func getCount<T, let Count : Int>(slots: Slots<T, Count>) -> Int
{
    var count = Count;
    count = count + getSize<Count>(slots.rest);
    return count;
}

//
// Generic arguments choose among overloaded functions by what each parameter takes:
// `describe<3>` names the function with the value parameter, and `describe<Bool>` the
// one with the type parameter.
//

func describe<T>(value: T) -> Int
{
    return 0;
}

func describe<let N : Int>(fixed: Fixed<N>) -> Int
{
    return N;
}

func useValueParameters(a: Fixed<3>, b: Fixed<3>, slots: Slots<Bool, 4>) -> Int
{
    let sum = a.add(b) + getSize<3>(a) + getCount<Bool, 4>(slots);
    return sum + describe<3>(a) + describe<Bool>(true);
}
