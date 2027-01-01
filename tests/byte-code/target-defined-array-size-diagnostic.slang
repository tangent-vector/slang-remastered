//TEST:INTERPRET(filecheck=CHECK,exit-code=1):

// An array size of `1 << N` with `N = 32` has a target-defined value, so it is not a compile-time
// constant. The compiler reports error E40012 for it.
// `tests/byte-code/target-defined-int-ops.slang` uses the same struct with `N = 3`.

struct Shifted<let N : int>
{
    var values : int[1 << N];
}

func main()
{
    var shifted : Shifted<32>;
    // CHECK-NOT: error[E99999]
    // CHECK-NOT: error[E99997]
    // CHECK: error[E40012]
    // CHECK-SAME: expected a compile-time constant
    printf("%d\n", shifted.values.getCount());
}
