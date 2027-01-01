//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// All declaration kinds allowed inside an interface.

interface IFoo
{
    associatedtype T;
    func method();
    subscript(i : int) -> int { get; }
    property p : int { get; }
    static @Compile let sVar : int = 0;
    
}
