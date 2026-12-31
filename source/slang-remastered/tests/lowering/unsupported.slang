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

// A generic declaration that states a `where` clause whose proposition is no
// conformance proposition is reported whole, with the declarations that it holds.

struct Bounded<T> where T == Int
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

// The bases of an interface are reported, and the interface is lowered with the
// requirements that it declares.

interface Solid : Shape
{
    func volume() -> Int;
}

// A requirement that the checker does not judge, such as a generic function, is reported,
// and so is the body of a function of an interface. The interface is lowered without either.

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
