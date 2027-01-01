//TEST:SIMPLE(filecheck=CHECK): -target spirv -fvk-use-entrypoint-name -enable-experimental-passes -O3

// This test checks that spirv-opt is running SROA (scalar replacement of aggregates) to
// hoist out all member variables of a struct. If this sucsessfully runs, we should not see
// any `OpCompositeConstruct` of our `%Data` struct.
// Note: SROA will only run for 100 elements if spirv-opt does not manually set the spirv-opt `scalar-replacement` option

//CHECK-NOT: OpCompositeConstruct %Data
struct Data
{
    var data0 : uint;
    var data1 : uint;
    var data2 : uint;
}

@Strand var globalVar : Data;
param bab : ByteAddressBuffer;
param outputBuffer : RWStructuredBuffer<uint>;

struct Payload_t
{
    var dataOut : uint;
}

[shader("anyhit")]
entry_point main1(payload : inout Payload_t)
{
    globalVar = bab.Load<Data>(0);
    payload.dataOut = globalVar.data0;
}

[shader("anyhit")]
entry_point main2(payload : inout Payload_t)
{
    globalVar = bab.Load<Data>(0);
    payload.dataOut = globalVar.data0;
}
