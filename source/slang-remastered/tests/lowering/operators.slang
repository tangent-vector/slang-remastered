#language slang remastered
module operators;

// This test shows the IR of the operators of the core module that change a place or
// work on bits, and of numeric literals with a suffix.

// An increment or a decrement becomes a `load` of its place, an `add` or a `sub` of the
// loaded value and the number one of its type, and a `store` of the result. The value
// of an operator after its operand is the loaded value, and the value of an operator
// before its operand is the result.

func steps(a : Int, u : UInt, x : Float) -> Int
{
    var i = a;
    var v = u;
    var f = x;
    let before = i++;
    let after = ++i;
    i--;
    --i;
    v++;
    f--;
    return before + after;
}

// A bitwise operator becomes the instruction of its operation, and a compound
// assignment of one reads and writes its place as the arithmetic ones do.

func bits(a : Int, b : Int, u : UInt) -> Int
{
    var r = (a & b) | (a ^ b);
    r = (a << 2) >> 1;
    r = ~r;
    r &= b;
    r |= b;
    r ^= b;
    r <<= 1;
    r >>= 1;
    var w = u & 0xFFu;
    w = w << 3u;
    return r;
}

// A shift takes the number of bits as a value of any integer type, and its instruction
// has the type of the number that it shifts.

func shifts(a : Int, u : UInt, b : UInt8) -> Int
{
    var r = a << u;
    r >>= b;
    return r;
}

// A literal with the suffix `u` is a constant of the type `UInt`, and a literal with
// the suffix `f` is a constant of the type `Float`.

func literals(u : UInt, x : Float) -> Float
{
    let masked = u & 0x10u;
    return x + 1.5f + Float(masked);
}
