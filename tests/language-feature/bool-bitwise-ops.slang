// Verify the results of the logical bit-operators `&`, `|` and `^` (and `^=`) on `bool` and
// `bool2` operands at run time, on every target.
//
// The operators are not equally supported by the targets. For example, WGSL defines `&` and `|`
// for `bool` and `vecN<bool>` but not `^`, so the WGSL emitter has to turn the exclusive-or into a
// not-equal comparison `!=`. That rewrite changes the operator precedence, so the test also puts
// `==` and `!=` comparisons next to `^`. Every combination of inputs is checked, because
// `a ^ b` and `a != b` agree on all of them only if the emitted code is correct.
//
// Each of the four threads gets one combination of the inputs `A`, `B` and `C`. The result of each
// operation goes to its own group of four elements in `output`, one element per thread.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 1 0 1], stride=4):name=A
param A : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 1 1], stride=4):name=B
param B : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 1 1 0], stride=4):name=C
param C : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<uint>;

// Writes `value` as 0 or 1 to the element of this thread in the group `group`.
func put(group : uint, tid : uint, value : bool)
{
    if (value)
    {
        output[group * 4 + tid] = 1;
    }
    else
    {
        output[group * 4 + tid] = 0;
    }
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var a : bool = A[tid] != 0;
    var b : bool = B[tid] != 0;
    var c : bool = C[tid] != 0;

    // Scalar operators.
    put(0, tid, a & b);
    put(1, tid, a | b);
    put(2, tid, a ^ b);

    var compound : bool = a;
    compound ^= b;
    put(3, tid, compound);

    // The operands of `^` are comparisons, which WGSL does not allow to be chained with `!=`.
    put(4, tid, (A[tid] == C[tid]) ^ (B[tid] == C[tid]));
    put(5, tid, (A[tid] != C[tid]) ^ (B[tid] != C[tid]));

    // Vector operators. The `.x` and `.y` components get different inputs.
    var va : bool2 = bool2(a, b);
    var vb : bool2 = bool2(c, c);

    var vand : bool2 = va & vb;
    put(6, tid, vand.x);
    put(7, tid, vand.y);

    var vor : bool2 = va | vb;
    put(8, tid, vor.x);
    put(9, tid, vor.y);

    var vxor : bool2 = va ^ vb;
    put(10, tid, vxor.x);
    put(11, tid, vxor.y);

    var vcompound : bool2 = va;
    vcompound ^= vb;
    put(12, tid, vcompound.x);
    put(13, tid, vcompound.y);
}

// scalar a & b
// CHECK: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// scalar a | b
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// scalar a ^ b
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// scalar a ^= b
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// scalar (a == c) ^ (b == c)
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// scalar (a != c) ^ (b != c)
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// vector .x va & vb
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// vector .y va & vb
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// vector .x va | vb
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// vector .y va | vb
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// vector .x va ^ vb
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// vector .y va ^ vb
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// vector .x va ^= vb
// CHECK-NEXT: 0
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// vector .y va ^= vb
// CHECK-NEXT: 0
// CHECK-NEXT: 1
// CHECK-NEXT: 0
// CHECK-NEXT: 1
