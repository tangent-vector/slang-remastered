//TEST:SIMPLE(filecheck=CHECK):-target spirv

//CHECK-NOT: OpCompositeConstruct
//CHECK-COUNT-1: OpStore

struct Data
{
    var bigArray : int[8];
    func fetch(i : int) -> int
    {
        return bigArray[i];
    }
}

param pData : ParameterBlock<Data>;
param result : int*;

[shader("compute")]
[numthreads(16,1,1)]
entry_point main([SystemValue("DispatchThreadID")] id : int)
{
    *result = pData.fetch(id);
}