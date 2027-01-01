//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// All declaration kinds allowed inside an extension.

struct Base { var x : int; }

extension Base
{
    struct Inner { var y : int; }
    enum E { A, B }
    func method() {}
    static func staticMethod() {}
    init() {}
    subscript(i : int) -> int { get { return 0; } }
    property p : int { get { return 0; } }
    static @Strand var sVar : int;
    typealias MyInt = int;
    
}
