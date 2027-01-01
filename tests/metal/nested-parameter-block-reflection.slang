//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type


// METAL: "name": "gParams",
// METAL: "binding": {"kind": "constantBuffer", "index": 0},

// METAL:"name": "pdata",
// METAL:"binding": {"kind": "uniform", "offset": 0, "size": 16, "elementStride": 4}
// METAL:"name": "tex",

// Since we will apply MetalArgumentBufferTier2, 'tex' here will just be a uniform.
// The pdata is a nested parameter block, so it will be a 64-bit device pointer which take
// 8 bytes. So the offset of `tex` will be 8 bytes.
// METAL:"binding": {"kind": "uniform", "offset": 8, "size": 8, "elementStride": 0}


// Check that there will be only two bindings.
//
// METAL: "name": "output",
// METAL: "binding": {"kind": "constantBuffer", "index": 1},
//

//TEST_INPUT: set gParams = new Params{new Data{{0,0,0}}, Texture2D(size=4, content=one)}
struct Data { var content : int3; }
struct Params
{
    var pdata : ParameterBlock<Data>;
    var tex : Texture2D;
}
param gParams : ParameterBlock<Params>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // BUF-COUNT-4: 1.000000
    output[0] = gParams.tex.Load(gParams.pdata.content);
}
