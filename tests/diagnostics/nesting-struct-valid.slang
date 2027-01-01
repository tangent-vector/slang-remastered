//TEST:SIMPLE(diag=CHECK,exit-code=0,non-exhaustive):

// All declaration kinds that ARE allowed inside a struct.
// No nesting-validation diagnostics (E31400) should fire.

struct S
{
    struct Inner { var x : int; }
    enum E { A, B }
    func method() {}
    static func staticMethod() {}
    subscript(i : int) -> int { get { return 0; } }
    property p : int { get { return 0; } }
    var field : int;
    static @Strand var sVar : int;
    typealias MyInt = int;
    typealias MyInt2 = int;
    
}
