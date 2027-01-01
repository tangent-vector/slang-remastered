//TEST:SIMPLE(filecheck=CHECK): -target spirv
struct ArrayLike<T>
{
}
extension<T : IDifferentiable> ArrayLike<T> : IDifferentiable
{
}

struct ExpectsDiff<T : IDifferentiable>
{
}

// test that using `ExpectsDiff<ArrayLike<T>>` is fine to the type system.
// this means that we must have checked the extension for `ArrayLike<T>` before
// we check the `t3` parameter for `test`.
func test<T : IDifferentiable>(t3 : ExpectsDiff<ArrayLike<T>>)
{
}

// CHECK: OpEntryPoint

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var v : ExpectsDiff<ArrayLike<float>> = ExpectsDiff<ArrayLike<float>>();
    test<float>(v);
}