#language slang remastered
module deferStatements;

// A `defer` statement ends its block with a `defer` instruction, which names three
// blocks:
//
// - The block in which the deferred statement begins
// - The block in which the code after the `defer` statement goes on
// - The block at the end of the scope that the `defer` statement stands in
//
// A block statement with a `defer` statement ends with a block of its own, which the
// end of its statements jumps to.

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

// A `defer` statement that is the whole of a branch of an `if` statement, of the body
// of a loop or of another deferred statement is a scope by itself. The block at the
// end of its scope is the block in which control goes on after that branch, that body
// or that deferred statement.

func alone(now : Bool, limit : Int)
{
    if (now)
        defer note(7);
    var i = 0;
    while (i < limit)
        defer i += 1;
    defer defer note(8);
    note(9);
}

// A `discard` statement is a `discard` instruction, after which its block goes on. It
// leaves no scope, so it changes nothing about a `defer` statement around it.

func drop(hidden : Bool)
{
    defer note(10);
    if (hidden)
        discard;
    note(11);
}
