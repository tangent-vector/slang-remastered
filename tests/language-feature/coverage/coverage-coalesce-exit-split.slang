// Verifies that coalescing stops at a call that may abandon the
// invocation. Statements in one basic block normally execute the same
// number of times, which is what lets them share a counter — but a
// callee that discards breaks that: the statements before the call run
// and the ones after it do not. Merging them onto one counter would
// misreport one side or the other, so the region must split at the
// call.
//
// The analysis is interprocedural: `maybeKill` discards only on one
// path, and the split still happens at its call site in `fragMain`.

//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -stage fragment -entry fragMain -trace-coverage
//TEST:SIMPLE(filecheck=BOOLEAN):-target spirv-asm -stage fragment -entry fragMain -trace-coverage -trace-coverage-boolean

func maybeKill(v : float)
{
    if (v < 0.5f)
        discard;
}

[shader("fragment")]
entry_point fragMain(uv : float2, [SystemValue("Target")] result : out float4)
{
    // One region up to and including the call...
    var a : float = uv.x + 1.0f;
    var b : float = a * 2.0f;
    maybeKill(b);
    // ...and a second region after it, because `maybeKill` may not
    // return.
    var c : float = b + 3.0f;
    { result = float4(c, c, c, 1.0f); return; }
}

// Four regions total: `maybeKill`'s `if` and its `discard` arm, then
// `fragMain` split either side of the call. Were the split missing,
// `fragMain` would contribute one region instead of two and slot 3
// would not exist.
//CHECK-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_0
//CHECK-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_1
//CHECK-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_2
//CHECK-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_3

// And no fifth region: the split is at the call, not at every
// statement.
//CHECK-NOT: %__slang_coverage {{.*}} %int_4

// Boolean recording changes what a probe writes, not where regions break, so
// the split has to survive it. The boolean test elsewhere only shows that a
// straight-line region still coalesces under this mode; nothing showed the
// exit analysis still fires, so a regression that split only under counting
// mode would pass every other test.
//BOOLEAN-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_2
//BOOLEAN-DAG: OpAccessChain {{.*}} %__slang_coverage {{.*}} %int_3
//BOOLEAN-NOT: OpAtomicIAdd
