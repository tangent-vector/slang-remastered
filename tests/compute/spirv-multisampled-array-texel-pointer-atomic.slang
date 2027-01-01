//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute -Wno-41024
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF): -output-using-type -xslang -Wno-41024

//TEST_INPUT: RWTexture2D(format=R32Uint, size=4, content = zero, arrayLength=2, sampleCount=two, mipMaps = 1):name rwTexture2DMSArray
[vk.binding(2)]
param rwTexture2DMSArray : RWTexture2DMSArray<uint>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var loc : uint3 = (uint2(0), 0);
    var prevVal : uint;
//CHECK: %{{.*}} = OpImageTexelPointer %{{.*}} %{{.*}} %{{.*}} %int_1
    InterlockedExchange(rwTexture2DMSArray[loc, 1], 3, prevVal);
    outputBuffer[0] = uint(true
            && rwTexture2DMSArray[loc, 1] == 3
            && rwTexture2DMSArray[loc, 0] == 0
            && prevVal == 0
            );
}

//BUF: 1