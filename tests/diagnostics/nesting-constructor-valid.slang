//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// Constructors are allowed in struct, extension, and enum.

struct S
{
    var x : int;
    init(v : int) { x = v; }
}

extension S
{
    init() { x = 0; }
}
