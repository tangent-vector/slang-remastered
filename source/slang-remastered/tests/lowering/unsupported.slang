#language slang remastered
module unsupported;

// Lowering lowers the rest of a module that holds a declaration, or a construct of a
// body, that it cannot lower. It also reports each of them, which this test does not
// show, because the test compares the IR alone.

interface Shape
{
}

func supported() -> Int
{
    return 1;
}

// A variable of a category that lowering does not handle is reported at each use, and
// the code that uses it is lowered with a placeholder for the variable.

@Strand var counter : Int;

func bump()
{
    counter = counter + 1;
}

// An enum whose case states its value is reported, and lowered as an enum whose cases
// state none.

enum Level
{
    low = 1,
    high = 5
}

func highest() -> Level
{
    return Level.high;
}

// The value of a compile-time constant has no block that could branch, or that could
// hold the read and the write of a compound assignment, so lowering reports a
// conditional and a compound assignment there, and gives the constant a placeholder.

@Global var total = 0;
@Compile let limit : Int = true ? 1 : 2;
@Compile let nothing : () = (total += 1);

// A generic declaration that states a `where` clause is reported whole, with the
// declarations that it holds.

struct Bounded<T> where T : Shape
{
    var content : T;

    func get() -> T
    {
        return content;
    }
}

// An extension is reported, whether or not it is generic.

struct Holder<T>
{
    var content : T;
}

extension<T> Holder<T> : Shape
{
}

// An interface with generic parameters is reported whole. A conformance to it is
// lowered as a witness table that has a placeholder for the interface, and a function
// with a constraint that names it takes such a witness table.

interface Source<T>
{
    func next() -> T;
}

struct Counter : Source<Int>
{
    func next() -> Int
    {
        return 1;
    }
}

func draw<S : Source<Int>>(source : S) -> Int
{
    return source.next();
}

// A requirement that is no function without generic parameters is reported, and so is
// the body of a function of an interface. The interface is lowered without either.

interface Labeled
{
    func label() -> Int;

    func relabel<U>(value : U) -> Int;

    static func fallback() -> Int
    {
        return 0;
    }
}

// A `return` in a constructor that stands after a `defer` statement of a scope around
// it is reported.

struct Tally
{
    var count : Int;

    init(early : Bool)
    {
        count = 0;
        defer count = 1;
        if (early)
            return;
        count = 2;
    }
}
