//TEST:SIMPLE(diag=CHECK):

// Extension inside a struct is not allowed (caught by parser).
// Extension inside another extension is also not allowed.

struct S1 { var x : int; }
struct S2 { var y : int; }

struct Container
{
    extension S1 {}
//CHECK:      ^^ declaration not allowed here
//CHECK:      ^^ extension is not allowed here.
}

extension S1
{
    extension S2 {}
//CHECK:      ^^ declaration not allowed here
//CHECK:      ^^ extension is not allowed here.
}
