// Test that TensorView reports correct size (56 bytes) and alignment (8 bytes) in reflection.

//TEST:REFLECTION(filecheck=CHECK):-stage compute -entry computeMain -target spirv -no-codegen

struct MyParams
{
    var tensor : TensorView<float>;
    var count : int;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(@Uniform params : MyParams)
{
}

// CHECK: "name": "params",
// CHECK: "name": "tensor",
// CHECK: "binding": {"kind": "uniform", "offset": 0, "size": 56
// CHECK: "name": "count",
// CHECK: "binding": {"kind": "uniform", "offset": 56, "size": 4
