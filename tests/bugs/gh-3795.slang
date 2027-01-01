//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpEntryPoint

struct Tester
{
    var values : uint[2];
}

struct TestPush
{
    var src : Tester*;
    var dst : uint*;
}

[vk.push_constant] param test_p : TestPush;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main([SystemValue("DispatchThreadID")] dtid : uint3)
{
    var value : uint = test_p.src.values[0];
    *test_p.dst = value;
}
