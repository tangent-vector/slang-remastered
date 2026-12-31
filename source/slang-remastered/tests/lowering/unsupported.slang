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

// An interface with generic parameters is reported whole, and a placeholder type
// stands for it. A conformance to it gets no witness table: a placeholder stands for
// its witness wherever a use passes it. A function with a constraint that names the
// interface takes a witness table of the placeholder type, and a call of a requirement
// looks the function up in that table. The default value of a parameter of such a
// requirement can name a generic parameter of the interface, which stands for the
// generic argument that the constraint states.

func widthOf<T>() -> Int
{
    return 1;
}

interface Source<T>
{
    func next() -> T;

    func skip(count : Int = widthOf<T>()) -> Int;
}

struct Counter : Source<Int>
{
    func next() -> Int
    {
        return 1;
    }

    func skip(count : Int) -> Int
    {
        return count;
    }
}

func draw<S : Source<Int>>(source : S) -> Int
{
    return source.next() + source.skip();
}

func drawFromCounter(counter : Counter) -> Int
{
    return draw(counter);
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
