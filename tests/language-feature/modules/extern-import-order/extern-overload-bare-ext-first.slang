// A bare reference to a name with a non-extern `int f(int)` and an `extern float f(float)` must
// stay ambiguous: they are different overloads, so `extern` must not make one of them win in
// `CompareLookupResultItems`. The result must not depend on the import order; this file imports
// `overloadext` first, see extern-overload-bare-def-first.slang for the swapped order.

//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv -stage compute -entry computeMain

import overloadext;
import overloaddef;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let g = f;
//CHECK: ambiguous reference to 'f'
    outputBuffer[0] = 1.0f;
}
