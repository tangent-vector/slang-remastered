//TEST:SIMPLE(diag=CHECK,exit-code=0,non-exhaustive):

// Subscript and property containers only allow accessors (and empty decls).

struct S
{
    // Valid: accessors inside subscript
    subscript(i : int) -> int
    {
        get { return 0; }
        set {}
    }

    // Valid: accessors inside property
    property p : int
    {
        get { return 0; }
        set(v : int) {}
    }
}
