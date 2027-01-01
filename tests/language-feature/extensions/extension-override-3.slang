//TEST:SIMPLE(filecheck=CHECK):-target spirv

// This test verifies that a generic method defined in an extension can be found.

// CHECK: OpEntryPoint
struct Test {
    func genericMethod<let u : int>(x : float2) {}
    subscript<T:__BuiltinIntegerType>(idx1 : T, idx2 : T) -> int
    {
        get { return 0; }
    }
}

extension Test {
    func genericMethod<let u : int>() {}
    subscript<T:__BuiltinIntegerType>(idx1 : T) -> int
    {
        get { return 1; }
    }
}

[shader("compute")]
entry_point main()
{
    var t : Test;
    t.genericMethod<3>();    // Should work - calls extension method
    var a : int = t[0];            // Should work - calls extension method
}
