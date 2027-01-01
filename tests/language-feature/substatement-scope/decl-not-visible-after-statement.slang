//TEST:SIMPLE(diag=CHECK):-target spirv

// A declaration written as the unbraced substatement of an `if`, `else`,
// `while`, `do`, `for`, or `defer` statement is scoped to that substatement,
// exactly as if the substatement were enclosed in braces. The declared name is
// therefore not visible to the statements that follow. See
// shader-slang/slang#12266 and shader-slang/slang#14118.

func afterIf(c : bool) -> int
{
    if (c) var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterElse(c : bool) -> int
{
    if (c) {} else var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterWhile(c : bool) -> int
{
    while (c) var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterDoWhile(c : bool) -> int
{
    do var i : int = 1; while (c);
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterFor() -> int
{
    for (var k : int = 0; k < 2; ++k) var i : int = k;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

// The following used to crash the compiler: the deferred declaration leaked
// into the enclosing scope, and the reference to it was lowered outside the
// deferred statement that owns the variable.

func afterDefer() -> int
{
    defer var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterDeferIf(c : bool) -> int
{
    defer if (c) var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterDeferWhile(c : bool) -> int
{
    defer while (c) var i : int = 1;
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}

func afterDeferDoWhile(c : bool) -> int
{
    defer do var i : int = 1; while (c);
    return i;
//CHECK:   ^ error E30015
//CHECK:   ^ undefined identifier 'i'.
}
