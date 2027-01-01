// byte-address-16bit-vector.slang

// Test that loading values using 16-bit vector types from
// byte-address buffers works as expected, on targets
// that support it.


// Note: disabled on D3D12 because some of the CI services don't have
// a recent enough build of dxc to support generic load/store.
//

//TEST:COMPARE_COMPUTE(targets=vk):-profile cs_6_2 -render-features half

// Unavailable on D3D and fxc-based targets, because fxc doesn't
// support loading anything besides `uint` from a byte-address
// buffer.
//
//DISABLE_TEST:COMPARE_COMPUTE_EX:-slang -compute -shaderobj


//TEST_INPUT:ubuffer(data=[0x00010002 0x00030004 0x00050006 0x00070008]):name=inputBuffer
param inputBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0xdeadbeef 0xdeadbeef 0xdeadbeef 0xdeadbeef]):name=tmpBuffer
param tmpBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Data
{
    var v : uint16_t2;
}

func test(val : int) -> int
{
    var offsetX : int = val*4;
    var offsetY : int = offsetX & 0xFF;

    var x : Data = inputBuffer.Load<Data>(offsetX);
    tmpBuffer.Store<Data>(offsetY, x);

    var y : uint16_t2 = tmpBuffer.Load<uint16_t2>(offsetX);
    return int(y.x)*256*16 + int(y.y);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    outputBuffer[tid] = test(tid);
}
