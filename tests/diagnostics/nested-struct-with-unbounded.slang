// Test that arrays and StructuredBuffers of nested structs with unbounded arrays are not allowed

//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv -stage compute -entry computeMain
// Using non-exhaustive because there are many cascading duplicate errors

// Struct containing unbounded array (must be last member)
struct StructWithUnbounded
{
    var value : float;
    var data : int[];  // Unbounded array must be last member
}

// Nested case
struct NestedUnbounded
//CHECK: function parameter cannot be unsized
{
    var id : int;
    var nested : StructWithUnbounded;  // Struct with unbounded array member
}

// Array of nested struct - should error
param nestedArray : NestedUnbounded[5];
//CHECK: arrays of non-addressable type not allowed

// StructuredBuffer of nested struct - should error
param nestedBuffer : StructuredBuffer<NestedUnbounded>;
//CHECK: non-addressable type cannot be used in StructuredBuffer

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Empty - we're just testing the declarations
}