//TEST:SIMPLE(filecheck=CHK): -target spirv -entry computeMain

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Group var gsVar : float4;

struct MyContainer<TYPE1 : __BuiltinArithmeticType>
{
    func store<TYPE2 : __BuiltinArithmeticType>(v : ref vector<TYPE2,4>)
    {
        v[0] = TYPE2(0);
        v[1] = TYPE2(1);
        v[2] = TYPE2(2);
        v[3] = TYPE2(3);
    }
}

[Shader("compute")]
[NumThreads(1, 1, 1)]
func computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var obj : MyContainer<float>;
    obj.store(gsVar);

    // CHK-NOT:warning 41017:
    outputBuffer[0] = gsVar.x;
}
