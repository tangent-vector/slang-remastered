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

// A generic declaration is reported, and so is each expression that uses one with
// generic arguments, which is lowered with a placeholder for its value. A type with
// generic arguments is lowered as the placeholder for a type.

struct Box<T>
{
    var content : T;
}

func identity<T>(value : T) -> T
{
    return value;
}

func unbox(box : Box<Int>) -> Int
{
    return identity<Int>(box.content);
}
