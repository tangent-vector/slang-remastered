//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -profile cs_6_3 -line-directive-mode none -source-embed-style u64 -source-embed-name hello64 

// CHECK: const uint64_t hello64[] = 
// CHECK: const size_t hello64_sizeInBytes =

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Test loop handling, with more complex structure

func calcThing(offset : int) -> int
{
    var total : int = 0;
    var another : int[2] = int[2](1, 2);
    
    for (var k : int = 0; k < 20; ++k)
    {       
        for (var i : int = 0; i < 17; ++i)
        {
            another[i & 1] += k + i;
        }
        
        total += another[k & 1];
        
        if ((k + 7) % 5 == 4)
        {
            return 1;
        }
    }
    
    if (total > 4)
    {
        total = -total;
    }
    
    return total;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{    
    var index : int = int(dispatchThreadID.x);

    outputBuffer[index] = calcThing(index);
}
