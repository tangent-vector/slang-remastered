// generic-value-parameters.slang

//
// A generic declaration can have a value parameter, for which a use of the declaration
// states a compile-time value, such as an integer literal, an enum case, or a value
// parameter that the use can name. This test lowers declarations with value parameters.
// The IR generic of such a declaration has an IR parameter of the type of the value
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
// A declaration can have type parameters and value parameters, in any order: `Slots`
// states a type parameter first, and `Padded` a value parameter.
//

struct Slots<T, let Count : Int>
{
    var first : T;
    var rest : Fixed<Count>;
}

struct Padded<let Count : Int, T>
{
    var padding : Fixed<Count>;
    var last : T;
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

func getPadding<let Count : Int, T>(padded: Padded<Count, T>) -> Int
{
    return getSize<Count>(padded.padding);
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

func useValueParameters(
    a: Fixed<3>,
    b: Fixed<3>,
    slots: Slots<Bool, 4>,
    padded: Padded<2, Bool>) -> Int
{
    let sum = a.add(b) + getSize<3>(a) + getCount<Bool, 4>(slots);
    return sum + getPadding<2, Bool>(padded) + describe<3>(a) + describe<Bool>(true);
}

//
// A call that states no generic arguments infers them from the types of its
// arguments. The type `Fixed<3>` of an argument makes the value parameter `N` the
// value `3`, and inside a generic function the type `Fixed<Count>` makes it the value
// parameter `Count`. Of the two functions `describe`, the one with the value
// parameter is the less general one, so a call with an argument of the type
// `Fixed<3>` calls it.
//

func getCountByInference<T, let Count : Int>(slots: Slots<T, Count>) -> Int
{
    return getSize(slots.rest);
}

func inferValueParameters(a: Fixed<3>, slots: Slots<Bool, 4>, padded: Padded<2, Bool>) -> Int
{
    let sum = getSize(a) + getCountByInference(slots) + getPadding(padded);
    return sum + describe(a) + describe(true);
}

//
// A value parameter can have an enum type, and its argument is then a case of the enum,
// or a value parameter of that type that the use can name. For a case, the argument of
// the `specialize` instruction is a constant of the type of the enum, whose number is
// the number of the cases before the case. The IR holds one instruction for a constant,
// so two uses of one case name one type.
//

enum Axis
{
    horizontal,
    vertical,
}

struct Ruler<let Along : Axis>
{
    var length: Int;

    func otherRuler(other: Ruler<Along>) -> Ruler<Along>
    {
        return other;
    }
}

func measureAlong<let Along : Axis>(ruler: Ruler<Along>) -> Int
{
    return ruler.length;
}

func useRulers(a: Ruler<Axis.vertical>, b: Ruler<Axis.vertical>) -> Int
{
    return measureAlong<Axis.vertical>(a.otherRuler(b)) + measureAlong(b);
}
