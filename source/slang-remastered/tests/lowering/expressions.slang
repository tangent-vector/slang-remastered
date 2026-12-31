#language slang remastered
module expressions;

// The operators of the core module become instructions, and a literal takes the type
// of its place.

func arithmetic(a : Int, b : Int) -> Int
{
    return (a + b) * 2 - a / b % 3;
}

func negated(a : Float) -> Float
{
    return -a * 1.5 + 1;
}

func compared(a : Int, b : Int) -> Bool
{
    return !(a < b) == (a >= b);
}

func called(a : Int) -> Int
{
    return arithmetic(called(a), 1);
}

func paired(a : Int, b : Bool) -> (Int, Bool)
{
    return (a, b);
}

func nothing() -> ()
{
    return ();
}
