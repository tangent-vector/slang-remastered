#language slang remastered
module variables;

// A global variable is storage with code for its initial value, a constant is its
// value, and a local `let` is the value that it was given.

@Global var counter = 3 * 4;
@Global var total : Float;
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
    return result;
}
