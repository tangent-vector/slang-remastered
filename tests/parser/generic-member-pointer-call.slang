//TEST:INTERPRET(filecheck=CHECK):
// Regression test for https://github.com/shader-slang/slang/issues/9810

struct Foo
{
    func Bar<let N : int>() -> int
    {
        return N;
    }

    func Bar<let N : int>(x : int) -> int 
    { 
        return N + x; 
    }
}

func main()
{
    var f : Foo;
    var foo : Foo* = &f;

    // A generic member call through a pointer must compile (no error 30101)
    // AND return the correct value.
    //CHECK: 42
    printf("%d\n", foo->Bar<42>());
}
