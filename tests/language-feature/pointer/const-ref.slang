// pointer-self-reference.slang

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER): -output-using-type -shaderobj
// Uses barriers, so not yet supported on LLVM.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Thing
{
    var value : int;
    var bigArray : int[128];

    // Check that we are not inserting local variables that are copies of `this` parameter.

    // CHECK: __device__ int Thing_getSum{{.*}}Thing{{.*}}*{{.*}}this{{.*}})
    // CHECK-NOT: Thing{{[a-zA-Z0-9_]*}} {{[a-zA-Z0-9_]+}}
    // CHECK: }
    [constref]
    func getSum() -> int
    {
        var result : int = 0;
        for (var i : int = 0; i < 128; i++)
        {
            result += bigArray[i];
        }
        return result;
    }
}

// Check that we are not inserting local variables that are copies of `thing` parameter.

// CHECK: __device__ int test{{.*}}Thing{{.*}}*{{.*}}thing{{.*}})
// CHECK-NOT: Thing{{[a-zA-Z0-9_]*}} {{[a-zA-Z0-9_]+}}
// CHECK: }

func test(thing : borrow Thing) -> int
{
    var sum0 : int = thing.getSum();
    AllMemoryBarrier();
    var sum1 : int = thing.getSum();
    return sum0 + sum1;
}

func caller(thing : Thing) -> int
{
    return test(thing);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;

    var thing : Thing = Thing();

    thing.bigArray[0] = 100;
    thing.bigArray[99] = 1;

    // BUFFER: 202
    outputBuffer[idx] = caller(thing);
}
