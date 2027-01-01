//TEST:SIMPLE(filecheck=CHECK): -target spirv -fvk-use-entrypoint-name

// CHECK: OpEntryPoint

param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point innerMain([SystemValue("DispatchThreadID")] id : int)
{
    output[id] = id;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point outerMain([SystemValue("DispatchThreadID")] id : int)
{
    innerMain(id);
}