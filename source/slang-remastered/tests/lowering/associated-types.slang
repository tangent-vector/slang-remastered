#language slang remastered
module associatedTypes;

// This test shows the IR of an associated type: its entry in the interface type, the
// type that a witness table gives its key, and the type that code names through a
// witness.

// An associated type has a key and an entry in the interface type, like a function of
// the interface. Its entry holds an `associated_type` instruction. The type of a
// function of the interface names the associated type as a `lookupWitness` of that key
// in the `thisTypeWitness` of the interface type, which stands for the witness that the
// conforming type conforms to the interface.

interface Container
{
    associatedtype Element;

    func first() -> Element;

    func count(element : Element) -> Int;
}

// The witness table of a conformance gives the key of an associated type the type that
// the struct has for it: the type that a type alias of the struct names, or a struct
// or an enum that the struct declares.

struct Counter : Container
{
    typealias Element = Int;

    var value : Int;

    func first() -> Int
    {
        return value;
    }

    func count(element : Int) -> Int
    {
        return value + element;
    }
}

struct Shelf : Container
{
    struct Element
    {
        var weight : Int;
    }

    var top : Element;

    func first() -> Element
    {
        return top;
    }

    func count(element : Element) -> Int
    {
        return element.weight;
    }
}

// The associated type of a generic struct can depend on the generic arguments of the
// struct, and the witness table then lies in the generic of the struct.

struct Pair<T> : Container
{
    typealias Element = (T, T);

    var left : T;

    func first() -> (T, T)
    {
        return (left, left);
    }

    func count(element : (T, T)) -> Int
    {
        return 2;
    }
}

// Generic code names the associated type of a type parameter through the witness
// parameter of the constraint: the type is a `lookupWitness` of the key of the
// associated type in that parameter.

func firstOf<C : Container>(container : C) -> C.Element
{
    let element : C.Element = container.first();
    return element;
}

func countFirst<C : Container>(container : C) -> Int
{
    return container.count(firstOf(container));
}

// A field can have the associated type of a type parameter of its struct as its type.

struct Slot<C : Container>
{
    var content : C.Element;
}

// When the type argument is a struct, the associated type is the type with which the
// struct satisfies it, so code outside the generic uses that type itself.

func firstOfCounter(counter : Counter) -> Int
{
    return firstOf(counter);
}

func weightOnShelf(shelf : Shelf) -> Int
{
    return firstOf(shelf).weight + countFirst(shelf);
}

func firstOfPair(pair : Pair<Float>) -> (Float, Float)
{
    return firstOf(pair);
}

func contentOfSlot(slot : Slot<Counter>) -> Int
{
    return slot.content;
}
