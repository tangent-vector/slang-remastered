//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

func invalidQueries(
    values : __UnsizedStructuredBuffer<uint>,
    writableValues : __UnsizedRWStructuredBuffer<uint>,
    bytes : __UnsizedByteAddressBuffer,
    writableBytes : __UnsizedRWByteAddressBuffer)
{
    var count : uint; var stride : uint;
    values.GetDimensions(count, stride);
    writableValues.GetDimensions(count, stride);
    bytes.GetDimensions(count);
    writableBytes.GetDimensions(count);
    values.getCount();
    writableValues.getCount();
}

// CHECK: 'GetDimensions' is not a member of
// CHECK: 'GetDimensions' is not a member of
// CHECK: 'GetDimensions' is not a member of
// CHECK: 'GetDimensions' is not a member of
// CHECK: 'getCount' is not a member of
// CHECK: 'getCount' is not a member of
