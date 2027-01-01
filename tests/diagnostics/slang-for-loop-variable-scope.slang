//TEST:SIMPLE(diag=CHECK):

// Slang loop variables stay scoped to their own loops. Sibling loop declarations and an
// ordinary declaration after a loop are valid, but a post-loop read needs an outer declaration.

func siblingLoopsAndLaterDeclaration()
{
    for (var i : int = 0; i < 2; ++i)
    {}
    for (var i : int = 0; i < 3; ++i)
    {}
    var i : int = 4;
}

func outerVariable() -> int
{
    var i : int = 7;
    for (var i : int = 0; i < 2; ++i)
    {}
    return i;
}

func readAfterLoop() -> int
{
    for (var i : int = 0; i < 2; ++i)
    {}
    return i;
/*CHECK:
           ^ undefined identifier
           ^ undefined identifier 'i'.
*/
}
