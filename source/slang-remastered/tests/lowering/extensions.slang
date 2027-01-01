#language slang remastered
module extensions;

// This test shows the IR of the conformances that extensions state, of the members of
// an extension, and of the uses of a type as a generic argument whose constraint holds
// by an extension.

interface Shape
{
    func area(scale : Int) -> Int;

    static func sides() -> Int;
}

// An extension has no instruction of its own. Each conformance that it states becomes a
// witness table for its extended type, as a conformance that the declaration of the
// type states does. The table pairs the key of each requirement with the member that
// satisfies it: a member of the extension, or a member of the type, as `sides` is here.
// A function of the extension that is not `static` takes an instance of the extended
// type, and each function of the extension carries the name of that type.

struct Square
{
    var side : Int;

    static func sides() -> Int
    {
        return 4;
    }
}

extension Square : Shape
{
    func area(scale : Int) -> Int
    {
        return this.side * this.side * scale;
    }
}

// An extension of an enum states a conformance of the enum in the same way.

enum Color
{
    case red;
    case green;
}

extension Color : Shape
{
    func area(scale : Int) -> Int
    {
        return scale;
    }

    static func sides() -> Int
    {
        return 0;
    }
}

// A conformance of a generic extension is a witness table in a generic, which has a
// parameter for each generic parameter of the extension. Each member of the extension
// lies in a generic with the same parameters. A type alias of the extension has no
// instruction: the table pairs the key of the associated type with the type that the
// alias names.

interface Container
{
    associatedtype Element;

    func first() -> Element;
}

struct Box<T>
{
    var content : T;
}

extension<T> Box<T> : Container
{
    typealias Element = T;

    func first() -> T
    {
        return this.content;
    }
}

// The generic of a conformance that an extension with a constraint states also has a
// parameter for the witness table of the constraint.

extension<T : Shape> Box<T> : Shape
{
    func area(scale : Int) -> Int
    {
        return this.content.area(scale);
    }

    static func sides() -> Int
    {
        return T.sides();
    }
}

// A function of a generic type can satisfy a requirement for a conformance that an
// extension states. The table of the extension names that function at the generic
// arguments of the extended type: the generic parameters of a generic extension, or the
// arguments that an extension without generic parameters states.

interface Sized
{
    func size() -> Int;
}

struct Pair<T>
{
    var first : T;
    var second : T;

    func size() -> Int
    {
        return 2;
    }
}

extension<U> Pair<U> : Sized
{
}

struct Slot<T>
{
    var content : T;

    func size() -> Int
    {
        return 1;
    }
}

extension Slot<Int> : Sized
{
}

// The declaration of a type and an extension can state one conformance, which the
// checker does not report yet. The two conformances share one witness table here,
// because neither lies in a generic. The conformance of the declaration comes first in
// the order of the stated conformances, also when the extension stands before the
// declaration, so the table holds what satisfies the requirements for that conformance.

extension Circle : Sized
{
    func size() -> Int
    {
        return 0;
    }
}

struct Circle : Sized
{
    func size() -> Int
    {
        return 1;
    }
}

func measure<T : Shape>(shape : T) -> Int
{
    return shape.area(2) + T.sides();
}

func firstOf<C : Container>(container : C) -> C.Element
{
    return container.first();
}

// A use of a declaration with a constraint passes the witness table of the conformance
// that an extension states for the type argument. For a generic extension, the use
// specializes the generic of the table at the generic arguments at which the extension
// applies to the type, and at the witness of each constraint of the extension, which
// can itself be a table of the same extension.

func measureAll(
    square : Square,
    color : Color,
    box : Box<Square>,
    nested : Box<Box<Square>>) -> Int
{
    return measure(square) + measure(color) + measure(box) + measure(nested) +
           measure(firstOf(box));
}
