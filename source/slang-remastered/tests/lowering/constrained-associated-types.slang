#language slang remastered
module constrainedAssociatedTypes;

// This test shows the IR of a base of an associated type: the entry of its conformance
// requirement in the interface type, the witness that a witness table gives its key,
// and the witness that code reaches through another witness.

interface Shape
{
    func area() -> Int;

    static func sides() -> Int;
}

// A base of an associated type is a requirement of its own, with a key and an entry in
// the interface type after the entry of the associated type. Its entry holds the type
// of the witness that satisfies it: the witness table type of the interface of the
// base.

interface Container
{
    associatedtype Element : Shape;

    func first() -> Element;
}

// The witness table of a conformance gives the key of the conformance requirement the
// witness that the type of the associated type conforms: here, the witness table of
// the conformance of `Square` to `Shape`.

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

// In a generic struct, that witness can be a witness parameter of the struct.

struct Shelf<S : Shape> : Container
{
    typealias Element = S;

    var top : S;

    func first() -> S
    {
        return top;
    }
}

// Generic code reaches a function of the base through the conformance requirement: the
// witness of the associated type is a `lookupWitness` of the key of the conformance
// requirement in the witness parameter, and the function is a `lookupWitness` of its
// own key in that witness.

func areaOfFirst<C : Container>(container : C) -> Int
{
    return container.first().area() + C.Element.sides();
}

// The witness of the associated type is also the argument of a witness parameter of
// another generic declaration.

func areaOf<S : Shape>(shape : S) -> Int
{
    return shape.area();
}

func areaOfFirstShape<C : Container>(container : C) -> Int
{
    return areaOf(container.first());
}

// The interface of a base can have a constrained associated type of its own, and code
// then reaches a requirement along a chain of witnesses.

interface Warehouse
{
    associatedtype Storage : Container;

    func storage() -> Storage;
}

func areaInWarehouse<W : Warehouse>(warehouse : W) -> Int
{
    let element : W.Storage.Element = warehouse.storage().first();
    return element.area();
}

// At a struct as the type argument, each witness is the witness table that the struct
// states.

struct Depot : Warehouse
{
    typealias Storage = Box;

    var box : Box;

    func storage() -> Box
    {
        return box;
    }
}

func areaInDepot(depot : Depot, shelf : Shelf<Square>) -> Int
{
    return areaInWarehouse(depot) + areaOfFirst(shelf) + areaOfFirstShape(depot.box);
}
