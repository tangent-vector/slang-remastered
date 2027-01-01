// trivial-fallthrough-var-different-init.slang
//
// Test trivial fall-through (case grouping) where grouped cases need to
// pass different initial values to shared code. This tests the IRParam/IRVar
// lowering for case grouping.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Verify HLSL output preserves case grouping structure for SM 6.0

// CHECK-HLSL: case int(0):
// CHECK-HLSL-NOT: break
// CHECK-HLSL: default:

// CHECK:      D2
// CHECK-NEXT: 69
// CHECK-NEXT: 23
// CHECK-NEXT: 7

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func test(val : int) -> int
{
    var result : int = 0;

    switch(val)
    {
    case 0:
    default:
        {
            // For case 0: compute 2 * 3 * 5 * 7 = 210
            // For default: compute 2 * 3 * 5 * 7 = 210
            var i : int = 2;
            i = i * 3;
            i = i * 5;
            result = i * 7;
        }
        break;
    case 1:
        {
            // compute 1 * 3 * 5 * 7 = 105
            var i : int = 1;
            i = i * 3;
            i = i * 5;
            result = i * 7;
        }
        break;
    case 2:
        {
            // compute 1 * 5 * 7 = 35
            var i : int = 1;
            i = i * 5;
            result = i * 7;
        }
        break;
    case 3:
        {
            // compute 1 * 7 = 7
            var i : int = 1;
            result = i * 7;
        }
        break;
    }

    return result;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    // Expected results:
    // tid=0: 210
    // tid=1: 105
    // tid=2: 35
    // tid=3: 7
    outputBuffer[tid] = test(int(tid));
}
