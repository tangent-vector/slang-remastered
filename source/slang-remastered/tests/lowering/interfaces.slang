#language slang remastered
module interfaces;

// An interface is an interface type, with a key and an entry for each function that it
// requires. The entry gives the key the type of the function, in which the type
// `this_type` of the interface stands for the conforming type. The key of a `static`
// function carries a decoration.

interface Shape
{
    func area(scale : Int) -> Int;

    static func sides() -> Int;
}

// A conformance of a struct is a witness table, which gives the key of each
// requirement the function of the struct that satisfies it.

struct Square : Shape
{
    var side : Int;

    func area(scale : Int) -> Int
    {
        return side * side * scale;
    }

    static func sides() -> Int
    {
        return 4;
    }
}

// A generic function with a constraint has a parameter for the witness table of the
// constraint, after the parameters for its generic type parameters. A call of a
// requirement on a value of the type parameter, or on the type parameter itself, looks
// the function up in that witness table by the key of the requirement.

func measure<T : Shape>(shape : T) -> Int
{
    return shape.area(2) + T.sides();
}

// A use of a declaration with a constraint passes the witness table of the conformance
// of the type argument, whether the source text states the generic arguments or the
// arguments of the call imply them.

func measureSquare(square : Square) -> Int
{
    return measure<Square>(square) + measure(square);
}

// For a generic type parameter as the type argument, the witness is the parameter that
// the code at hand has for the constraint of that type parameter.

func measureTwice<T : Shape>(shape : T) -> Int
{
    return measure<T>(shape) + measure(shape);
}

// A conformance of a generic struct is a witness table in a generic, which a use
// specializes at the generic arguments of the type. Those arguments include the
// witness of each constraint of the struct.

struct Scaled<T : Shape> : Shape
{
    var inner : T;
    var factor : Int;

    func area(scale : Int) -> Int
    {
        return inner.area(scale * factor);
    }

    static func sides() -> Int
    {
        return T.sides();
    }
}

func measureScaled(shape : Scaled<Square>) -> Int
{
    return measure(shape);
}
