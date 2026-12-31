#language slang remastered
module deferStatements;

// A `defer` statement ends its block with a `defer` instruction, which names the block
// in which the deferred statement begins, the block in which the code after the
// statement goes on, and the block at the end of the scope that the statement stands
// in. A block statement with a `defer` statement ends with a block of its own, which
// the end of its statements jumps to. A `discard` statement ends its block with a
// `discard` instruction.

@Global var log : Int = 0;

func note(n : Int)
{
    log = n;
}

func leave(early : Bool) -> Int
{
    defer note(1);
    if (early)
        return 1;
    note(2);
    return 2;
}

func nest(limit : Int)
{
    var i = 0;
    while (i < limit)
    {
        defer note(3);
        i += 1;
        {
            defer { note(4); note(5); }
            if (i == 2)
                continue;
            if (i == 4)
                break;
        }
        note(6);
    }
}

func alone(now : Bool)
{
    if (now)
        defer note(7);
    note(8);
}

func drop(hidden : Bool)
{
    if (hidden)
        discard;
    note(9);
}
