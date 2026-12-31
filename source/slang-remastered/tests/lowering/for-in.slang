// for-in.slang

//
// A `for`-`in` statement runs its body once for each element of an array, in the
// order of the elements. This test lowers such statements. The loop computes the
// array once, counts the index of the element at hand in a variable of the IR, and
// has the blocks of a C-style `for` statement: a `continue` jumps to the block that
// adds one to the index, and a `break` to the block after the loop.
//

func sum(values: Int[4]) -> Int
{
    var total = 0;
    for (value in values)
    {
        total += value;
    }
    return total;
}

//
// The element count can be a generic value parameter, and the element type a generic
// type parameter.
//

func count<T, let N : Int>(values: T[N]) -> Int
{
    var count = 0;
    for (value in values)
    {
        count += 1;
    }
    return count;
}

//
// The sequence is a value that the loop computes once: here, the result of a call.
// The pattern can state the type of the variable.
//

func makeValues() -> Int[3]
{
    return Int[](1, 2, 3);
}

func sumOfSmallValues(limit: Int) -> Int
{
    var total = 0;
    for (value: Int in makeValues())
    {
        if (value == 2)
        {
            continue;
        }
        if (value > limit)
        {
            break;
        }
        total += value;
    }
    return total;
}

//
// The elements of an array of arrays are arrays.
//

func sumOfRows(rows: Int[2][3]) -> Int
{
    var total = 0;
    for (row in rows)
    {
        for (value in row)
        {
            total += value;
        }
    }
    return total;
}
