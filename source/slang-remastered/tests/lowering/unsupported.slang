#language slang remastered
module unsupported;

// Lowering lowers the rest of a module that holds a declaration that it cannot lower.
// It also reports that declaration, which this test does not show, because the test
// compares the IR alone.

enum Color
{
    case red;
}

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
