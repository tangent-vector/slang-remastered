#language slang remastered
module expressions;

// The operators of the core module become instructions, and a literal takes the type
// that the expression around it expects. A call becomes a call instruction, also when a
// function calls itself. A tuple becomes a tuple of its elements, each of which takes
// the element type at its position where a tuple type is expected, and the empty tuple
// becomes the value of `void`. A compound assignment reads the place of its first
// operand, applies its operation, and writes the result back.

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

func pairedLiterals() -> (Int, (Float, Bool))
{
    return (1, (2, true));
}

func nothing() -> ()
{
    return ();
}

func accumulated(a : Int) -> Int
{
    var sum = a;
    sum += 2;
    sum *= sum;
    return sum;
}
