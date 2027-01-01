// Test permuto encoder backward pass using the ITrainableEncoder interface
// This test verifies backward differentiation through Encoder.encode() with HyperParameters
//
// Reference: tiny-cuda-nn permuto.h encoding
// Run the CUDA reference first: cd tiny-cuda-nn/build && ./permuto_jit_test b

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF): -output-using-type -xslang -experimental-feature

import slang.neural;
import "permuto-encoder-precomputed-constants";
import "permuto-reference-data";

@Compile let EPSILON : float = 0.1f;  // Allow for floating-point precision differences

// Type aliases using precomputed constants
typealias InArray = InlineVector<float, lc_nPosDims>;
typealias OutArray = InlineVector<float, lc_nFeatures>;
typealias Encoder = PermutoEncoder<float, lc_nPosDims, lc_featureDimPerEntry, lc_log2HashmapSize, lc_nLevels, InArray, OutArray>;

// ============================================================================
// Build HyperParameters from precomputed flat arrays
// ============================================================================

func buildHyperParameters() -> Encoder.HyperParameters
{
    var params : Encoder.HyperParameters;
    params.maxLevel = lc_maxLevel;

    [ForceUnroll]
    for (var level : uint = 0; level < lc_nLevels; ++level)
    {
        params.levelInfo[level].currentLevelIndex = lc_levelIndices[level];
        params.levelInfo[level].offsetOfFeatureTable = lc_offsets[level];
        params.levelInfo[level].featureTableSize = lc_tableSizes[level];
        params.levelInfo[level].scale = lc_scales[level];

        [ForceUnroll]
        for (var dim : uint = 0; dim < lc_nPosDims; ++dim)
        {
            params.levelInfo[level].scalesPerDim[dim] = lc_scalesPerDim[level * lc_nPosDims + dim];
            params.levelInfo[level].shiftsPerDim[dim] = lc_shiftsPerDim[level * lc_nPosDims + dim];
        }
    }

    return params;
}

// ============================================================================
// Buffers
// ============================================================================

// Feature table buffer: will be initialized by threads with value[i] = i
// Total size: 1024 * 2 = 2048 floats
//TEST_INPUT: set gFeatureTable = ubuffer(count=2048, stride=4)
param gFeatureTable : RWStructuredBuffer<float>.Handle;

// Gradient buffer for feature table (dL/dparams)
//TEST_INPUT: set gDFeatureTable = ubuffer(count=2048, stride=4)
param gDFeatureTable : RWStructuredBuffer<float>.Handle;

// Output buffer for dL/dpos: N_POSITIONS * N_POS_DIMS = 512 floats
//TEST_INPUT:ubuffer(count=512, stride=4):name=gDLdPosBuffer
param gDLdPosBuffer : RWStructuredBuffer<float>;

// Verification result buffer: [0] = position pass count, [1] = param pass count
//TEST_INPUT:ubuffer(count=2, stride=4):out,name=gVerifyBuffer
param gVerifyBuffer : RWStructuredBuffer<uint>;

// ============================================================================
// Differentiable Forward Pass using Interface
// ============================================================================

/// Differentiable forward pass using Encoder.encode with HyperParameters
[Differentiable]
func encodeWithInterface(
    position : InArray,
    hyperParams : Encoder.HyperParameters,
    featureAddress : BindlessAddress<float>) -> OutArray
{
    var encoder : Encoder = Encoder(hyperParams);
    return encoder.encode<BindlessAddress<float>>(position, featureAddress);
}

/// Compute backward pass by calling bwd_diff on encodeWithInterface
func encodeBackward(
    position : InArray,
    hyperParams : Encoder.HyperParameters,
    featureAddress : BindlessAddress<float>,
    dfeatureAddress : BindlessAddress<float>,
    dL_dpos : out InArray)
{
    // Create differential pair for position
    var dPosition : InArray = InArray();
    var dpPosition = diffPair(position, dPosition);

    // Create differential pair for feature address
    var dpFeatureAddress = DifferentialPtrPair<BindlessAddress<float>>(featureAddress, dfeatureAddress);

    // Upstream gradient: all ones for all output features
    var dL_dy : OutArray = OutArray(1.0f);

    // Call backward pass on encodeWithInterface
    bwd_diff(encodeWithInterface)(dpPosition, hyperParams, dpFeatureAddress, dL_dy);

    // Extract position gradient
    dL_dpos = dpPosition.d;
}

// ============================================================================
// Verification Functions
// ============================================================================

/// Verify dL/dpos for a position against expected values
func verifyPosition(verifyIdx : uint, posIdx : uint) -> bool
{
    [ForceUnroll]
    for (var dim : uint = 0; dim < lc_nPosDims; ++dim)
    {
        var outIdx : uint = posIdx * lc_nPosDims + dim;
        var expectedIdx : uint = verifyIdx * lc_nPosDims + dim;
        var expected : float = EXPECTED_DL_DPOS[expectedIdx];
        var actual : float = gDLdPosBuffer[outIdx];
        var diff : float = abs(actual - expected);
        if (diff > EPSILON)
        {
            return false;
        }
    }
    return true;
}

/// Verify dL/dparams (feature table gradients) against expected values
func verifyParam(verifyIdx : uint) -> bool
{
    var paramIdx : uint = VERIFY_PARAM_INDICES[verifyIdx];
    var expected : float = EXPECTED_DL_DPARAMS[verifyIdx];
    var actual : float = gDFeatureTable[paramIdx];
    var diff : float = abs(actual - expected);
    return diff <= EPSILON;
}

// ============================================================================
// Main Compute Shader
// ============================================================================

[shader("compute")]
[numthreads(256, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var posIdx : uint = dispatchThreadID.x;
    if (posIdx >= lc_nPositions) return;

    // Initialize feature table: value[i] = i
    // Each thread handles 8 values
    var baseIdx : uint = posIdx * 8;
    [ForceUnroll]
    for (var i : uint = 0; i < 8; ++i)
    {
        var idx : uint = baseIdx + i;
        if (idx < lc_featureTableSize)
        {
            gFeatureTable[idx] = idx;
            gDFeatureTable[idx] = 0.0f;  // Initialize gradient to zero
        }
    }

    // Barrier to ensure all threads have finished initializing
    AllMemoryBarrierWithGroupSync();

    // Compute position: center of grid cell in [0, 1]
    var x : uint = posIdx % lc_gridSize;
    var y : uint = posIdx / lc_gridSize;
    var position : InArray;
    position[0] = (float(x) + 0.5f) / float(lc_gridSize);
    position[1] = (float(y) + 0.5f) / float(lc_gridSize);

    // Create addresses for feature table and its gradient
    var featureAddress : BindlessAddress<float> = BindlessAddress<float>(gFeatureTable);
    var dfeatureAddress : BindlessAddress<float> = BindlessAddress<float>(gDFeatureTable);

    // Build HyperParameters from precomputed flat arrays
    var hyperParams : Encoder.HyperParameters = buildHyperParameters();

    // Compute backward pass using the interface
    var dL_dpos : InArray;
    encodeBackward(position, hyperParams, featureAddress, dfeatureAddress, dL_dpos);

    // Write dL/dpos to buffer
    gDLdPosBuffer[posIdx * lc_nPosDims + 0] = dL_dpos[0];
    gDLdPosBuffer[posIdx * lc_nPosDims + 1] = dL_dpos[1];

    // Barrier to ensure all threads have finished writing results
    AllMemoryBarrierWithGroupSync();

    // Only thread 0 does the verification
    if (posIdx != 0) return;

    // Verify the 16 selected positions for dL/dpos
    var posPassCount : uint = 0;
    [ForceUnroll]
    for (var i : uint = 0; i < NUM_VERIFY_POSITIONS; ++i)
    {
        if (verifyPosition(i, VERIFY_POSITIONS[i]))
        {
            posPassCount++;
        }
    }

    // Verify the 64 selected feature table gradients
    var paramPassCount : uint = 0;
    [ForceUnroll]
    for (var i : uint = 0; i < NUM_VERIFY_PARAMS; ++i)
    {
        if (verifyParam(i))
        {
            paramPassCount++;
        }
    }

    // Output: [0] = position pass count (expect 16), [1] = param pass count (expect 64)
    gVerifyBuffer[0] = posPassCount;
    gVerifyBuffer[1] = paramPassCount;
}

// Expected output: all 16 position verifications and all 64 param verifications should pass
// BUF: 16
// BUF-NEXT: 64
