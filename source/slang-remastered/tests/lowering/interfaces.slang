#language slang remastered
module interfaces;

// This test shows the IR of an interface, of a conformance to one, and of each use of
// a constraint, and that the order in which a module declares them does not matter.

// An interface becomes, in the IR, an interface type, which has a key and an entry for
// each function that the interface requires. A key names a requirement wherever the
// IR refers to it. The entry gives the key the type of the function, in which the type
// `this_type` of the interface stands for the conforming type. The key of a `static`
// function carries a decoration.

interface Shape
{
    func area(scale : Int) -> Int;

    static func sides() -> Int;
}

// A conformance of a struct becomes a witness table, which gives the key of each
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

// An interface, a generic type with a constraint that names the interface, and a
// conformance to the interface can each mention the others, and a module can declare
// them in any order. Here the struct `Leaf` comes first. Its function mentions
// `Branch<Leaf>`, which takes the witness table of the conformance of `Leaf`, and the
// type of that witness table names the interface `Node`, whose requirement mentions
// `Branch<Leaf>` again.

struct Leaf : Node
{
    func attach(parent : Branch<Leaf>) -> Int
    {
        return 1;
    }
}

struct Branch<T : Node>
{
    var child : T;
}

interface Node
{
    func attach(parent : Branch<Leaf>) -> Int;
}

func attachLeaf(leaf : Leaf, branch : Branch<Leaf>) -> Int
{
    return leaf.attach(branch);
}

// The IR has one witness table for an interface type and a conforming type. A struct
// that states one interface twice has two conformances, which the checker does not
// report yet, and both are that one table.

struct Circle : Shape, Shape
{
    func area(scale : Int) -> Int
    {
        return 3 * scale;
    }

    static func sides() -> Int
    {
        return 0;
    }
}

func measureCircle(circle : Circle) -> Int
{
    return measure(circle);
}
