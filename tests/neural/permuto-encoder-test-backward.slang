// Test permuto encoder backward pass using autodiff

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF): -output-using-type -xslang -experimental-feature

import slang.neural;
import "permuto-reference-data";

// Test configuration (must match CUDA reference permuto_jit_test.cu)
@Compile let N_POS_DIMS : int = 2;
@Compile let FEATURE_DIM_PER_ENTRY : int = 2;
@Compile let N_LEVELS : uint = 4;
@Compile let N_FEATURES : uint = N_LEVELS * uint(FEATURE_DIM_PER_ENTRY);  // 8
@Compile let GRID_SIZE : uint = 16;  // 16x16 positions
@Compile let N_POSITIONS : uint = GRID_SIZE * GRID_SIZE;  // 256

// Hash table size: 2^LOG2_HASHMAP_SIZE per level (matching PermutoEncodingTemplated)
@Compile let LOG2_HASHMAP_SIZE : uint = 8;
@Compile let HASHMAP_SIZE : uint = 1u << LOG2_HASHMAP_SIZE;  // 256 entries per level
@Compile let TOTAL_TABLE_SIZE : uint = HASHMAP_SIZE * N_LEVELS;  // 1024 entries total
@Compile let FEATURE_TABLE_SIZE : uint = TOTAL_TABLE_SIZE * uint(FEATURE_DIM_PER_ENTRY);  // 2048 floats

// Encoder configuration
@Compile let BASE_SCALE : float = 4.0f;
@Compile let LOG2_PER_LEVEL_SCALE : float = 1.5f;
@Compile let MAX_LEVEL_RATIO : float = 1.1f;  // Matches tiny-cuda-nn default

// Type alias for the encoder
typealias InArray = float[N_POS_DIMS];
typealias OutArray = float[N_FEATURES];
typealias Encoder = PermutoEncoder<float, N_POS_DIMS, FEATURE_DIM_PER_ENTRY, LOG2_HASHMAP_SIZE, N_LEVELS, InArray, OutArray>;

@Compile let EPSILON : float = 0.1f;  // Allow for floating-point precision differences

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

/// Differentiable forward pass that encodes position through all levels
/// Returns the concatenated output features from all levels
[Differentiable]
func encodeAllLevels(
    position : float[N_POS_DIMS],
    featureAddress : BindlessAddress<float>,
    output : out float[N_FEATURES])
{
    // Process all levels
    [ForceUnroll]
    for (var level : uint = 0; level < N_LEVELS; ++level)
    {
        neural_unittest.testEncodePerLevel<float, N_POS_DIMS, FEATURE_DIM_PER_ENTRY, LOG2_HASHMAP_SIZE, N_LEVELS, InArray, OutArray>(
            level, MAX_LEVEL_RATIO * float(N_LEVELS), BASE_SCALE, LOG2_PER_LEVEL_SCALE, 1337u,
            position, featureAddress, output);
    }
}

/// Compute backward pass for all levels by calling bwd_diff on encodeAllLevels
func encodeBackwardAllLevels(
    position : float[N_POS_DIMS],
    featureAddress : BindlessAddress<float>,
    dfeatureAddress : BindlessAddress<float>,
    dL_dpos : out float[N_POS_DIMS])
{
    // Create differential pair for position
    var dPosition : float[N_POS_DIMS] = float[N_POS_DIMS](0.0f, 0.0f);
    var dpPosition = diffPair(position, dPosition);

    // Create differential pair for feature address
    var dpFeatureAddress = DifferentialPtrPair<BindlessAddress<float>>(featureAddress, dfeatureAddress);

    // Upstream gradient: all ones for all output features
    var dL_dy : float[N_FEATURES];
    [ForceUnroll]
    for (var i : uint = 0; i < N_FEATURES; ++i)
    {
        dL_dy[i] = 1.0f;
    }

    // Call backward pass on the whole encodeAllLevels function
    bwd_diff(encodeAllLevels)(dpPosition, dpFeatureAddress, dL_dy);

    // Extract position gradient
    dL_dpos[0] = dpPosition.d[0];
    dL_dpos[1] = dpPosition.d[1];
}

/// Verify dL/dpos for a position against expected values
func verifyPosition(verifyIdx : uint, posIdx : uint) -> bool
{
    [ForceUnroll]
    for (var dim : uint = 0; dim < uint(N_POS_DIMS); ++dim)
    {
        var outIdx : uint = posIdx * uint(N_POS_DIMS) + dim;
        var expectedIdx : uint = verifyIdx * uint(N_POS_DIMS) + dim;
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

[shader("compute")]
[numthreads(256, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var posIdx : uint = dispatchThreadID.x;
    if (posIdx >= N_POSITIONS) return;

    // Initialize feature table: value[i] = i
    // Each thread handles 8 values
    var baseIdx : uint = posIdx * 8;
    [ForceUnroll]
    for (var i : uint = 0; i < 8; ++i)
    {
        var idx : uint = baseIdx + i;
        if (idx < FEATURE_TABLE_SIZE)
        {
            gFeatureTable[idx] = idx;
            gDFeatureTable[idx] = 0.0f;  // Initialize gradient to zero
        }
    }

    // Barrier to ensure all threads have finished initializing
    AllMemoryBarrierWithGroupSync();

    // Compute position: center of grid cell in [0, 1]
    var x : uint = posIdx % GRID_SIZE;
    var y : uint = posIdx / GRID_SIZE;
    var position : float[N_POS_DIMS];
    position[0] = (float(x) + 0.5f) / float(GRID_SIZE);
    position[1] = (float(y) + 0.5f) / float(GRID_SIZE);

    // Create addresses for feature table and its gradient
    var featureAddress : BindlessAddress<float> = BindlessAddress<float>(gFeatureTable);
    var dfeatureAddress : BindlessAddress<float> = BindlessAddress<float>(gDFeatureTable);

    // Compute backward pass for all levels
    var dL_dpos : float[N_POS_DIMS];
    encodeBackwardAllLevels(position, featureAddress, dfeatureAddress, dL_dpos);

    // Write dL/dpos to buffer
    gDLdPosBuffer[posIdx * uint(N_POS_DIMS) + 0] = dL_dpos[0];
    gDLdPosBuffer[posIdx * uint(N_POS_DIMS) + 1] = dL_dpos[1];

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
