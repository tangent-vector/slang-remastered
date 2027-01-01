//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// The base types have the names `int`, `float` and `bool` in the legacy language, and the
// core module of the remastered front end declares those names as well. The test compiles
// an entry point that calls a function whose signature uses each of the three names.
//
// Both front ends pass this test.

// CHECK: OpEntryPoint GLCompute %computeMain

func isAbove(value : int, limit : float, isStrict : bool) -> bool
{
    if (isStrict)
        return value > 3;
    return value >= 3;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let isLarge : bool = isAbove(4, 2.5, true);
}
