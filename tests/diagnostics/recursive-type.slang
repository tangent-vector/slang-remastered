//TEST:SIMPLE(diag=CHECK):-target spirv

struct Outer {
/*CHECK:
       ^^^^^ type contains cyclic reference
       ^^^^^ type 'Outer' contains cyclic reference to itself.
*/
    var next : Outer; // non-pointer
    var y : int;
}
param Buf : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point csmain() {
    var outer : Outer;
    outer.y = 0;
    Buf[0] = outer.y;
}
