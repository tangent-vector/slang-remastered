//TEST:INTERPRET(filecheck=CHECK):

// A function that defines an operator is named by the token of the operator, and the
// modifiers `prefix` and `postfix` say where a unary operator is written. The test runs
// a program that applies a binary, a prefix, and a postfix operator to a `struct`.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

struct Meters
{
    var count : int;
}

func +(left : Meters, right : Meters) -> Meters
{
    return Meters(left.count + right.count);
}

prefix func -(operand : Meters) -> Meters
{
    return Meters(0 - operand.count);
}

postfix func ++(operand : inout Meters) -> Meters
{
    let before = operand;
    operand.count = operand.count + 1;
    return before;
}

func main()
{
    var length = Meters(3) + Meters(4);
    let negated = -length;
    let before = length++;

    // CHECK: 8 -7 7
    printf("%d %d %d\n", length.count, negated.count, before.count);
}
