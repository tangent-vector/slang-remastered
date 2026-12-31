#language slang remastered
module loops;

// A `for` statement has a block for its step, which the end of its body and a
// `continue` both jump to, and which jumps to the block that tests the condition. Its
// initializer runs before the loop, in the block that the statement stands in. A
// `do`-`while` statement runs its body first, and tests its condition in a block after
// the body, which a `continue` jumps to. A jump with a label goes to the blocks of the
// loop that the label stands on.

func sum(n : Int) -> Int
{
    var total = 0;
    for (var i = 0; i < n; i += 1)
    {
        if (i == 3)
        {
            continue;
        }
        total += i;
    }
    return total;
}

func firstAbove(limit : Int) -> Int
{
    var x = 0;
    for (;;)
    {
        x = x + 1;
        if (x > limit)
        {
            break;
        }
    }
    return x;
}

func countPairs(n : Int) -> Int
{
    var count = 0;
    rows: for (var i = 0; i < n; i += 1)
    {
        for (var j = 0; j < n; j += 1)
        {
            if (j > i)
            {
                continue rows;
            }
            if (i + j > 10)
            {
                break rows;
            }
            count += 1;
        }
    }
    return count;
}

func countDown(n : Int) -> Int
{
    var x = n;
    do
    {
        x -= 1;
        if (x == 5)
        {
            continue;
        }
    } while (x > 0);
    return x;
}
