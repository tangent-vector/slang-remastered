// existential-short-circuit.slang

// Test that a method call on an existential in an operand that is skipped (the right side of
// `&&`/`||`, or an arm of `?:`) does not evaluate its receiver.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IPred
{
    func test() -> bool;
    func testN<let N : int>() -> bool;
}

struct Pred : IPred
{
    var v : int;
    func test() -> bool { return v != 0; }
    func testN<let N : int>() -> bool { return v == N; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// Create a receiver and count how often the one for `slot` is evaluated.
func make(slot : int) -> IPred
{
    outputBuffer[slot] += 1;
    return Pred(1);
}

// Receivers 0-5 are in skipped operands and stay 0, receivers 6-11 are in evaluated operands and
// are evaluated once, and slot 12 is 1 when every result is correct.
// CHECK: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var f : bool = tid.x != 0;
    var t : bool = tid.x == 0;

    // Skipped operands.
    var r0 : bool = f && make(0).test();
    var r1 : bool = f && make(1).testN<1>();
    var r2 : bool = t || make(2).test();
    var r3 : bool = t || make(3).testN<1>();

    // Evaluated operands.
    var r4 : bool = t && make(8).test();
    var r5 : bool = t && make(9).testN<1>();
    var r6 : bool = f || make(10).test();
    var r7 : bool = f || make(11).testN<1>();

    // One arm of each `?:` is skipped and the other is evaluated.
    var r8 : bool = t ? make(6).test() : make(4).test();
    var r9 : bool = f ? make(5).testN<1>() : make(7).testN<1>();

    outputBuffer[12] = (!r0 && !r1 && r2 && r3 && r4 && r5 && r6 && r7 && r8 && r9) ? 1 : 0;
}
