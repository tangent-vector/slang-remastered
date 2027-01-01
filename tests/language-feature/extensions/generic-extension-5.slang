//TEST:INTERPRET(filecheck=CHECK):
interface IGen<A>
{
    associatedtype TB;
    func getVal() -> TB;
}

struct Foo1<A> : IGen<A>
{
    typealias TB = int;
    var val : int = 0;
    func getVal() -> TB
    {
       return val; 
    }
}

struct Foo2<A> : IGen<A>
{
    typealias TB = int;
    var val : int = 0;
    func getVal() -> TB
    {
       return val; 
    }
}

struct Logic<A1, C1 : IGen<A1>, C2 : IGen<A1>>
{
    var val : int = 0;
}

extension<A, C1, C2> Logic<A, C1, C2>
    where C1 : IGen<A>
    where C2 : IGen<A>
    where C1.TB == C2.TB
{
    [mutating]
    func setVal(dataIn : int)
    {
        val = dataIn;
    }
}

func main()
{
    var logic : Logic<int, Foo1<int>, Foo2<int>>;
    logic.setVal(42);
    var result : int = logic.val;
    printf("Result: %d\n", result);
    // CHECK: Result: 42
}