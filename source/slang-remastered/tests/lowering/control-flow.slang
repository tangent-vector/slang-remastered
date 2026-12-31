#language slang remastered
module controlFlow;

// A statement that branches or jumps ends its block and starts new ones. A statement
// after a jump gets a block that nothing jumps to, and control that reaches the end of
// a body returns. A conditional, and the operators `&&` and `||`, which are conditionals,
// branch as an `if` statement does, and give their value through a variable. A
// conditional of the type `()` has no value to give, and no variable.

func choose(a : Bool) -> Int
{
    if (a)
    {
        return 1;
    }
    return 2;
}

func chooseEither(a : Bool) -> Int
{
    var result = 0;
    if (a)
    {
        result = 1;
    }
    else
    {
        result = 2;
    }
    return result;
}

func count(n : Int) -> Int
{
    var i = 0;
    while (i < n)
    {
        i = i + 1;
        if (i == 3)
        {
            continue;
        }
        if (i > 100)
        {
            break;
        }
    }
    return i;
}

func afterReturn() -> Int
{
    return 1;
    return 2;
}

func chosen(c : Bool, a : Int, b : Int) -> Int
{
    return c && a < b ? a : b;
}

func either(a : Bool, b : Bool) -> Bool
{
    return a || b;
}

func note(value : Int)
{
}

func noteOne(c : Bool, a : Int, b : Int)
{
    c ? note(a) : note(b);
}

func withoutReturn(a : Bool)
{
    if (a)
    {
        return;
    }
}
