// TODO: Remove `glsl` from the targets when https://github.com/shader-slang/slang/issues/14593 is fixed. The Vulkan validation layer
// reports a cube image view that is used with a cube array image type
// (VUID-vkCmdDispatch-viewType-07752).
//TEST:COMPARE_COMPUTE(targets=vk):
//TEST:COMPARE_COMPUTE(targets=vk):-profile cs_6_0
// TODO(JS): Doesn't work on vk currently
// TODO(JS): Doesn't work on CUDA as there aren't any CUDA functions to get dimensions.
// Not supported in WGSL: 1D array texture not supported in WGSL
// Not supported in LLVM: textures are not currently available

//TEST_INPUT: Texture1D(size=4, content = one):name t1D
param t1D : Texture1D<float>;
//TEST_INPUT: Texture2D(size=8, content = one):name t2D
param t2D : Texture2D<float>;
//TEST_INPUT: Texture3D(size=2, content = one):name t3D
param t3D : Texture3D<float>;
//TEST_INPUT: TextureCube(size=16, content = one):name tCube
param tCube : TextureCube<float>;

//TEST_INPUT: Texture1D(size=2, content = one, arrayLength=2):name t1DArray
param t1DArray : Texture1DArray<float>;
//TEST_INPUT: Texture2D(size=4, content = one, arrayLength=3):name t2DArray
param t2DArray : Texture2DArray<float>;
//TEST_INPUT: TextureCube(size=16, content = one, arrayLength=1):name tCubeArray
param tCubeArray : TextureCubeArray<float>;

//TEST_INPUT: Sampler:name samplerState
param samplerState : SamplerState;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;

    var mipWidth : uint = 0;
    var mipHeight : uint = 0;
    var mipDepth : uint = 0;
    var mipCount : uint = 1;
    var elementCount : uint = 0;

    var width : uint = 0;
    var height : uint = 0;
    var depth : uint = 0;

    switch (idx)
    {
        case 0:
        {
            t1D.GetDimensions(width);
            t1D.GetDimensions(0, mipWidth, mipCount);
            break;
        }
        case 1:
        {
            t2D.GetDimensions(width, height);
            t2D.GetDimensions(0, mipWidth, mipHeight, mipCount);
            break;
        }
        case 2:
        {
            t3D.GetDimensions(width, height, depth);
            t3D.GetDimensions(0, mipWidth, mipHeight, mipDepth, mipCount);
            break;
        }
        case 3:
        {
            tCube.GetDimensions(width, height);
            tCube.GetDimensions(0, mipWidth, mipHeight, mipCount);
            break;
        }
        case 4:
        {
           t1DArray.GetDimensions(width, elementCount);
           t1DArray.GetDimensions(0, mipWidth, elementCount, mipCount);
           break;
        }
        case 5:
        {
           t2DArray.GetDimensions(width, height, elementCount);
           t2DArray.GetDimensions(0, mipWidth, mipHeight, elementCount, mipCount);
           break;
        }
        case 6:
        {
           tCubeArray.GetDimensions(width, height, elementCount);
           tCubeArray.GetDimensions(0, mipWidth, mipHeight, elementCount, mipCount);
           break;
        }
    }

    width = (mipWidth != width) ? ~0 : width;
    height = (mipHeight != height) ? ~0 : height;
    depth = (mipDepth != depth) ? ~0 : depth;

    // Only depth or element count can be set
    if (depth == 0 && elementCount > 0)
    {
        depth = elementCount;
    }

    var val : uint = ((0xff & width) << 24) | ((0xff & height) << 16) | ((0xff & depth) << 8) | (mipCount);

    outputBuffer[idx] = float(val);
}
