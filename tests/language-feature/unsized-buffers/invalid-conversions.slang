//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

// Conversion cannot reconstruct a missing count or grant write access to a read-only resource.
func invalidConversions(
    values : __UnsizedStructuredBuffer<uint>,
    writableValues : __UnsizedRWStructuredBuffer<uint>,
    bytes : __UnsizedByteAddressBuffer,
    writableBytes : __UnsizedRWByteAddressBuffer,
    sizedValues : StructuredBuffer<uint>,
    sizedBytes : ByteAddressBuffer)
{
    var sizedValuesAgain : StructuredBuffer<uint> = values;
    var sizedWritableValues : RWStructuredBuffer<uint> = writableValues;
    var sizedBytesAgain : ByteAddressBuffer = bytes;
    var sizedWritableBytes : RWByteAddressBuffer = writableBytes;
    var writableFromReadOnly : __UnsizedRWStructuredBuffer<uint> = sizedValues;
    var writableBytesFromReadOnly : __UnsizedRWByteAddressBuffer = sizedBytes;
}

// CHECK: type mismatch
// CHECK: expected an expression of type 'StructuredBuffer<uint, DefaultDataLayout>', got '__UnsizedStructuredBuffer<uint, DefaultDataLayout>'
// CHECK: type mismatch
// CHECK: expected an expression of type 'RWStructuredBuffer<uint, DefaultDataLayout>', got '__UnsizedRWStructuredBuffer<uint, DefaultDataLayout>'
// CHECK: type mismatch
// CHECK: expected an expression of type 'ByteAddressBuffer', got '__UnsizedByteAddressBuffer'
// CHECK: type mismatch
// CHECK: expected an expression of type 'RWByteAddressBuffer', got '__UnsizedRWByteAddressBuffer'
// CHECK: type mismatch
// CHECK: expected an expression of type '__UnsizedRWStructuredBuffer<uint, DefaultDataLayout>', got 'StructuredBuffer<uint, DefaultDataLayout>'
// CHECK: type mismatch
// CHECK: expected an expression of type '__UnsizedRWByteAddressBuffer', got 'ByteAddressBuffer'
