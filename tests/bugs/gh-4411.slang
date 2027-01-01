//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

//TEST_INPUT:RWTexture1D(format=R32Uint, size=8, content = zero, mipMaps = 1):name=texture1D
param texture1D : RWTexture1D<uint>;

//TEST_INPUT:RWTexture2D(format=R32Uint, size=8, content = zero, mipMaps = 1):name=texture2D
param texture2D : RWTexture2D<uint>;

//TEST_INPUT:ubuffer(data=[0]):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
entry_point computeMain() {
    texture1D[1].x = 15;
    texture2D[uint2(2, 3)].x = 16;

    outputBuffer[0] = uint(true
            && texture1D[1].x == 15
            && texture2D[uint2(2, 3)].x == 16
        );
    //BUF: 1
}
