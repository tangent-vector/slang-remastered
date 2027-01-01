//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo<T> {
    associatedtype Output : IBar;
    func foo(other : T) -> Output;
}

interface IBar { func getId() -> int; }

struct Ant:IBar { func getId() -> int { return 0; } }
struct Bat:IBar { func getId() -> int { return 1; } }
struct Cat:IBar { func getId() -> int { return 2; } }
struct Dog:IBar { func getId() -> int { return 3; } }
struct Ewe:IBar { func getId() -> int { return 4; } }
struct Fox:IBar { func getId() -> int { return 5; } }
struct Gnu:IBar { func getId() -> int { return 6; } }

extension Ant: IFoo<Bat> {
    typealias Output = Cat;
    func foo(other : Bat) -> Cat { return Cat(); }
}
extension Ant: IFoo<Dog> {
    typealias Output = Ewe;
    func foo(other : Dog) -> Ewe { return Ewe(); }
}
extension Ant: IFoo<Fox> {
    typealias Output = Gnu;
    func foo(other : Fox) -> Gnu { return Gnu(); }
}

func test<T:IFoo<Fox>>(v : T) -> int {
    return v.foo(Fox()).getId();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain() {
    var a : Ant;
    // CHECK: 6
    output[0] = test(a);
}