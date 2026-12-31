#language slang remastered
module switchStatements;

// A `switch` statement ends its block with a `switch` instruction, which names a block
// for each value of a case, the block of the `default` case, and the block after the
// statement. A statement without a `default` case goes to the block after it when no
// case states the value of its subject. A case that reaches its end jumps to the block
// after the statement, as a `break` does, and a `continue` in a case goes to the loop
// around the statement. A subject of an enum is turned into the number of its case,
// and the values of the cases are those numbers.

enum Color { red, green, blue }

func rank(color : Color) -> Int
{
    switch (color)
    {
    case Color.red:
        return 1;
    case Color.green:
    case Color.blue:
        let other = 2;
        return other;
    }
    return 0;
}

func classify(n : Int) -> Int
{
    var result = 0;
    switch (n)
    {
    case 0:
        result = 1;
        break;
    case 1:
    case 2:
        result = 2;
    default:
        result = 3;
        break;
    }
    return result;
}

func countUntil(limit : Int) -> Int
{
    var count = 0;
    steps: while (count < limit)
    {
        count += 1;
        switch (count)
        {
        case 3:
            continue;
        case 7:
            break steps;
        default:
            break;
        }
        count += 1;
    }
    return count;
}
