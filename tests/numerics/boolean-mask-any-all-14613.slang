// Verify that `any`/`all` resolve for scalar, vector, and matrix bool masks when slang.numerics is
// imported, and that the interface-generic mask wrappers stay reachable for generic code. Every
// call must resolve by rank (unranked core overloads over the rank -10 wrappers), never through the
// deprecated generic-parameter-count tie-breaker, which the CPU run rejects as a warning-as-error.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type -Xslang -experimental-feature -Xslang -warnings-as-errors -Xslang 40021
//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -o boolean-mask-any-all-14613.spv -experimental-feature

// CHECK: type: int32_t
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer

import slang.numerics;

param outputBuffer : RWStructuredBuffer<int>;

// Resolves `any`/`all` in a generic context constrained only by IBooleanMask, where the
// interface-generic wrapper is the sole candidate.
func reduceMask<M : IBooleanMask>(mask : M) -> bool
{
    return any(mask) && all(mask);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var scalar : bool = true;
    var mixed : bool3 = bool3(true, false, true);
    var mixedMatrix : bool2x2 = bool2x2(true, false, false, true);

    outputBuffer[0] = int(any(scalar) == scalar);
    outputBuffer[1] = int(all(scalar) == scalar);
    outputBuffer[2] = int(any(mixed) == true);
    outputBuffer[3] = int(all(mixed) == false);
    outputBuffer[4] = int(reduceMask(scalar) == scalar);
    outputBuffer[5] = int(reduceMask(mixed) == false);
    outputBuffer[6] = int(any(mixedMatrix) == true);
    outputBuffer[7] = int(all(mixedMatrix) == false);
}
