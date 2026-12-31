#language slang remastered
module whereClauses;

// This test shows the IR of a `where` clause that states a conformance proposition:
// the parameter of its witness in the generic of the declaration, after the parameters
// of the constraints that the type parameters state after their names, and the witness
// that a use of the declaration passes for it.

interface Shape
{
    func area() -> Int;

    static func sides() -> Int;
}

interface Container
{
    associatedtype Element;

    func first() -> Element;
}

struct Square : Shape
{
    var side : Int;

    func area() -> Int
    {
        return side * side;
    }

    static func sides() -> Int
    {
        return 4;
    }
}

struct Box : Container
{
    typealias Element = Square;

    var content : Square;

    func first() -> Square
    {
        return content;
    }
}

// A `where` clause about a type parameter gives the generic a witness parameter, as a
// constraint after the name of the parameter does.

func areaOf<T>(shape : T) -> Int where T : Shape
{
    return shape.area() + T.sides();
}

// A `where` clause can be about an associated type of a type parameter. The type of the
// witness parameter of the clause is a witness table type for the associated type, which
// is a `lookupWitness` in the witness parameter of the constraint of the type parameter.

func areaOfFirst<C : Container>(container : C) -> Int where C.Element : Shape
{
    return container.first().area() + C.Element.sides();
}

// One `where` clause can give a type parameter the associated type that another clause
// is about.

func areaOfFirstOf<C>(container : C) -> Int where C : Container where C.Element : Shape
{
    return container.first().area();
}

// A struct states `where` clauses as a function does, and its members use the
// witnesses of the clauses.

struct Pair<C> where C : Container where C.Element : Shape
{
    var left : C;
    var right : C;

    func area() -> Int
    {
        return left.first().area() + right.first().area();
    }
}

// A `where` clause of a declaration can be about a type parameter of a declaration
// around it. The generic of the inner declaration has the witness parameter.

struct Holder<T>
{
    var content : T;

    func areaWith<U>(other : U) -> Int where T : Shape where U : Shape
    {
        return content.area() + other.area();
    }
}

// A use of a declaration passes a witness for each `where` clause after the witnesses
// of the constraints that the type parameters state: for `areaOfFirst`, the witness
// table of the conformance of `Box` to `Container`, and then that of the conformance of
// `Square` to `Shape`.

func useWhereClauses(square : Square, box : Box, pair : Pair<Box>, holder : Holder<Square>) -> Int
{
    return areaOf(square) + areaOfFirst(box) + areaOfFirstOf(box) + pair.area()
        + holder.areaWith(square);
}

// A generic function passes on its own witnesses, the witness parameter of a `where`
// clause among them.

func areaOfBoth<A, B>(a : A, b : B) -> Int
    where A : Shape
    where B : Container
    where B.Element : Shape
{
    return areaOf(a) + areaOfFirst(b);
}
