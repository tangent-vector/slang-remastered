//TEST:SIMPLE(diag=CHECK_NOT_SUPP): -entry computeMain -stage compute -target spirv

//TEST:SIMPLE(diag=CHECK_SUPP,exit-code=0):
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3507: 'func_0': Not all control paths return a value

// Some compilation targets allow missing returns while some do not.
// This test ensures that either errors and warnings are emitted appropriately.

param out : RWStructuredBuffer<uint>;

//CHECK_SUPP: non-void function does not return in all cases
func func() -> uint
/*CHECK_NOT_SUPP:
     ^^^^ non-void function does not return in all cases
     ^^^^ non-void function must return
     ^^^^ non-void function must return in all cases for target
*/
{
}

[shader("compute")]
entry_point computeMain()
{
    out[0] = func();
}
