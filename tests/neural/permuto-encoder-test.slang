// Test permuto encoder forward pass

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF): -output-using-type -xslang -experimental-feature

import slang.neural;
import "permuto-reference-data";

// Test configuration (must match CUDA reference permuto_reference.cu and permuto_jit_test.cu)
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

@Compile let EPSILON : float = 0.1f;  // Allow for floating-point precision differences between Slang and CUDA

// ============================================================================
// Buffers
// ============================================================================

// Feature table buffer: will be initialized by threads with value[i] = i
// Total size: 1024 * 2 = 2048 floats
//TEST_INPUT: set gFeatureTable = ubuffer(count=2048, stride=4)
param gFeatureTable : RWStructuredBuffer<float>.Handle;

// Output buffer: store all results (N_POSITIONS * N_FEATURES = 2048 floats)
//TEST_INPUT:ubuffer(count=2048, stride=4):name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

// Verification result buffer: pass count
//TEST_INPUT:ubuffer(count=1, stride=4):out,name=gVerifyBuffer
param gVerifyBuffer : RWStructuredBuffer<uint>;

/// Initialize feature table: each thread fills part of the table with value[i] = i
func initFeatureTable(threadIdx : uint)
{
    // 256 threads, 2048 values -> each thread handles 8 values
    // Thread i handles indices [i*8, i*8+1, ..., i*8+7]
    var baseIdx : uint = threadIdx * 8;
    [ForceUnroll]
    for (var i : uint = 0; i < 8; ++i)
    {
        var idx : uint = baseIdx + i;
        if (idx < FEATURE_TABLE_SIZE)
        {
            gFeatureTable[idx] = idx;
        }
    }
}

/// Check if a position index is one of the verification positions
func getVerifyIndex(posIdx : uint) -> int
{
    [ForceUnroll]
    for (var i : uint = 0; i < NUM_VERIFY_POSITIONS; ++i)
    {
        if (VERIFY_POSITIONS[i] == posIdx)
        {
            return int(i);
        }
    }
    return -1;
}

/// Verify results for a position against expected values
func verifyPosition(verifyIdx : uint, posIdx : uint) -> bool
{
    // Compare with expected values
    [ForceUnroll]
    for (var f : uint = 0; f < N_FEATURES; ++f)
    {
        var outIdx : uint = posIdx * N_FEATURES + f;
        var expectedIdx : uint = verifyIdx * N_FEATURES + f;
        var expected : float = EXPECTED_FORWARD_VALUES[expectedIdx];
        var actual : float = gOutputBuffer[outIdx];
        var diff : float = abs(actual - expected);
        if (diff > EPSILON)
        {
            return false;
        }
    }
    return true;
}

[shader("compute")]
[numthreads(256, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var posIdx : uint = dispatchThreadID.x;

    // Initialize feature table: each thread fills part of the table with value[i] = i
    initFeatureTable(posIdx);

    // Barrier to ensure all threads have finished initializing the feature table
    AllMemoryBarrierWithGroupSync();

    if (posIdx >= N_POSITIONS) return;

    // Compute position: center of grid cell in [0, 1]
    var x : uint = posIdx % GRID_SIZE;
    var y : uint = posIdx / GRID_SIZE;
    var position : float[N_POS_DIMS];
    position[0] = (float(x) + 0.5f) / float(GRID_SIZE);
    position[1] = (float(y) + 0.5f) / float(GRID_SIZE);

    // Create address for feature table
    var featureAddress : BindlessAddress<float> = BindlessAddress<float>(gFeatureTable);

    // Initialize output array
    var result : OutArray;

    // Process each level
    [ForceUnroll]
    for (var level : uint = 0; level < N_LEVELS; ++level)
    {
        neural_unittest.testEncodePerLevel<float, N_POS_DIMS, FEATURE_DIM_PER_ENTRY, LOG2_HASHMAP_SIZE, N_LEVELS, InArray, OutArray>(
            level, MAX_LEVEL_RATIO * float(N_LEVELS), BASE_SCALE, LOG2_PER_LEVEL_SCALE, 1337u,
            position, featureAddress, result);
    }

    // Write output
    [ForceUnroll]
    for (var f : uint = 0; f < N_FEATURES; ++f)
    {
        gOutputBuffer[posIdx * N_FEATURES + f] = result[f];
    }

    // Barrier to ensure all threads have finished writing results
    AllMemoryBarrierWithGroupSync();

    // Only thread 0 does the verification
    if (posIdx != 0) return;

    // Verify the 16 selected positions
    var passCount : uint = 0;
    [ForceUnroll]
    for (var i : uint = 0; i < NUM_VERIFY_POSITIONS; ++i)
    {
        if (verifyPosition(i, VERIFY_POSITIONS[i]))
        {
            passCount++;
        }
    }

    // Output: 16 means all passed
    gVerifyBuffer[0] = passCount;
}

// Expected output: all 16 verification positions should pass
// BUF: 16
