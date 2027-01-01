//TEST:INTERPRET(filecheck=CHECK):

// Regression test for lowering a default generic value argument that depends
// on a static member of a constrained type parameter.

interface I
{
    static @Compile let f : int;
}

struct S<T, let f : int>
{
    static func get() -> int
    {
        return f;
    }
}

typealias X<T : I, let f : int = T.f> = S<T, f>;

struct A : I
{
    static @Compile let f : int = 1;
}

param x : X<A>;

func main()
{
    printf("%d\n", X<A>.get());
    // CHECK: 1
}
