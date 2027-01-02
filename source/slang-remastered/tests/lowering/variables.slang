#language slang remastered
module variables;

// A variable with a storage rate is storage with code for its initial value, and
// storage alone when it has no initial value. The type of that storage states the rate
// of a global variable and of a group-shared variable, and no rate for a per-strand
// variable. A constant is its value, and a local `let` is the value that it was given.
// A local `let` without an initial value, such as `unset`, is a `Poison` value, which
// the module holds.

@Global var counter = 3 * 4;
@Global var total : Float;
@Strand var calls : Int = 0;
@Group var shared : Int[4];
@Compile let limit : Int = 10;
@Compile let scale = limit * 2;

func next() -> Int
{
    counter = counter + 1;
    let previous = counter - 1;
    let unset : Int;
    var result = previous;
    if (counter > limit)
    {
        result = scale;
    }
    total = 0.5;
    calls = calls + 1;
    shared[calls] = result;
    return result;
}
