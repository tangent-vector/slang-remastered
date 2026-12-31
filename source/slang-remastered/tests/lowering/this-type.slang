#language slang remastered
module thisType;

// This test shows the IR of the name `This`. Inside an interface it names the
// conforming type, which is the `this_type` of the interface type in the type of a
// requirement, and whose members are found through the `thisTypeWitness` of the
// interface. Inside a struct it names the type of the struct.

interface Monoid
{
    static func identity() -> This;

    func combine(other : This) -> This;
}

interface Source
{
    associatedtype Item;

    func next() -> Item;
}

// The conforming type of `Counted` has the associated type `Item` through the base
// `Source`, so the type of `peek` looks the witness table of the base up in the
// `thisTypeWitness` of `Counted`, and `Item` in that witness table.

interface Counted : Source
{
    func peek() -> This.Item;
}

struct Sum : Monoid
{
    var total : Int;

    static func identity() -> This
    {
        return This.zero();
    }

    func combine(other : This) -> This
    {
        return other;
    }

    static func zero() -> Sum
    {
        return This.identity();
    }
}

struct Ones : Counted, Source
{
    typealias Item = Int;

    func next() -> Int
    {
        return 1;
    }

    func peek() -> Int
    {
        return 1;
    }
}

// In a generic struct, `This` is the struct at its own generic parameters.

struct Pair<T>
{
    var first : T;

    func other(pair : This) -> This
    {
        return pair;
    }
}

func fold<T : Monoid>(a : T, b : T) -> T
{
    return a.combine(b).combine(T.identity());
}

func take<T : Counted>(counted : T) -> T.Item
{
    return counted.peek();
}

func use(sum : Sum, ones : Ones, pair : Pair<Int>) -> Int
{
    let folded : Sum = fold(sum, Sum.zero());
    let same : Pair<Int> = pair.other(pair);
    return take(ones);
}
