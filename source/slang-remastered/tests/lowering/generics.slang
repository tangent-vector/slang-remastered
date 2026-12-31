#language slang remastered
module generics;

// A generic function is a generic that holds the function. A call of it calls the
// generic at the types of its generic arguments.

func identity<T>(value : T) -> T
{
    return value;
}

func callIdentity() -> Int
{
    return identity<Int>(1);
}

// A generic struct is a generic that holds the struct type. Each member of the struct
// has a generic of its own, with parameters of its own for the generic parameters of
// the struct.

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

    // A generic member lies in two generics: that of the struct holds that of the
    // member, and a call gives each its arguments.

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
