#language slang remastered
module generics;

// A generic function is a generic that holds the function. A call of it calls the
// generic at the types that are its generic arguments.

func identity<T>(value : T) -> T
{
    return value;
}

func callIdentity() -> Int
{
    return identity<Int>(1);
}

// A generic struct is a generic that holds the struct type. Each function of the
// struct, and each type nested in it, has a generic of its own, with parameters of its
// own for the generic parameters of the struct. A field of the struct is one key,
// which stands in the module.

struct Box<T>
{
    var content : T;

    init(value : T)
    {
        content = value;
    }

    func get() -> T
    {
        return content;
    }

    // A generic member lies in two generics of its own: one with parameters for the
    // generic parameters of the struct, around one with parameters for those of the
    // member. A call gives each its arguments.

    func replaced<U>(value : U) -> Box<U>
    {
        return Box<U>(value);
    }

    struct Pair
    {
        var first : T;
        var second : T;
    }
}

func useBox(box : Box<Int>) -> Float
{
    var changed = box;
    changed.content = box.get();
    let other = changed.replaced<Float>(1.5);
    return other.content;
}

func firstOf(pair : Box<Bool>.Pair) -> Bool
{
    return pair.first;
}

// A case of a generic enum is a value of the enum at its generic arguments.

enum Choice<T>
{
    yes,
    no
}

func choose() -> Choice<Int>
{
    return Choice<Int>.no;
}

// A `switch` statement turns a subject of a generic enum into the number of its enum
// case, as it does for an enum that is not generic.

func rank(choice : Choice<Int>) -> Int
{
    switch (choice)
    {
    case Choice<Int>.yes:
        return 1;
    default:
        return 0;
    }
}

// The default value of a parameter of a generic function is lowered at the call, where
// each generic parameter of the function stands for its argument.

func zero<T>() -> Int
{
    return 0;
}

func pad<T>(value : T, count : Int = zero<T>()) -> Int
{
    return count;
}

func callPad() -> Int
{
    return pad<Float>(2.5);
}

// A call of a generic function that states no generic arguments lowers as a call that
// states the generic arguments that the checker infers: the callee is a `specialize`
// of the generic at those generic arguments.

func inferArguments(box : Box<Int>) -> Float
{
    let same = identity(box);
    return same.replaced(2.5).content;
}

// A call that states the generic arguments of the first generic parameters of a
// function alone lowers in the same way: the callee is a `specialize` of the generic
// at the stated generic arguments, and at those that the checker infers for the other
// generic parameters.

func keepFirst<T, U>(first : T, second : U) -> T
{
    return first;
}

func inferOtherArguments(box : Box<Int>) -> Float
{
    return keepFirst<Float>(2.5, box);
}

// A generic function that calls itself with its own parameter as the argument calls
// itself at its own generic parameter: the callee is a `specialize` of the generic of
// the function, and the generic argument is the parameter of that generic.

func descend<T>(value : T) -> T
{
    return descend(value);
}
