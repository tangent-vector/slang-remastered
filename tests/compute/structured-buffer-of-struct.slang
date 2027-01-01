//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK:      2
// CHECK-NEXT: 1
// CHECK-NEXT: 4
// CHECK-NEXT: 3
// CHECK-NEXT: 6
// CHECK-NEXT: 5
// CHECK-NEXT: 8
// CHECK-NEXT: 7

struct S
{
    var a : int;
    var b : int;
}

//TEST_INPUT:ubuffer(data=[1 2 3 4 5 6 7 8], stride=8):out,name=buf
param buf : RWStructuredBuffer<S>;

func test(s : S) -> S
{
    var s : S = s;
    s.a = s.a ^ s.b;
    s.b = s.a ^ s.b;
    s.a = s.a ^ s.b;
    return s;
}

[shader("compute")]
[numthreads(4, 1, 1)]
// void computeMain(uint i : SV_GroupIndex)
// {
//     buf[i] = test(buf[i]);
// }
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    buf[dispatchThreadID.x] = test(buf[dispatchThreadID.x]);
}
