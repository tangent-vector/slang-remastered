// `countof` requires a statically known element count. An unsized array has
// none, so it must be rejected with a checker diagnostic rather than lowered to
// a `kIROp_CountOf` that no pass folds and no backend emits (which previously
// produced an internal "unexpected IR opcode" error at emit). (shader-slang/slang#13093)

//TEST:SIMPLE(diag=CHECK):

param outBuf : RWStructuredBuffer<int>;
param gArr : int[];

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outBuf[0] = countof(gArr);
    //CHECK: invalid countof argument
    //CHECK: argument to countof must be a type pack, tuple, value pack, or fixed-size array
}
