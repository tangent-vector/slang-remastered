// A swizzle is writable only if its base is and it has no duplicate components. Vector swizzles
// already followed this rule; matrix and tuple swizzles of an immutable value used to be accepted
// as assignment targets and as `out`/`inout` arguments.

//TEST:SIMPLE(diag=CHECK): -target spirv -entry main -stage compute

func matrixLet() -> float
{
    let m = float4x4(0);
    m._m00 = 1;
//CHECK:   ^ E30011
//CHECK:   ^ left of '=' is not an l-value.
    return m[0][0];
}

func matrixConstParam(m : float4x4) -> float
{
    m._m00_m11 = float2(1, 2);
//CHECK:       ^ E30011
//CHECK:       ^ left of '=' is not an l-value.
    return m[0][0];
}

func tupleLet() -> float
{
    let t = makeTuple(1.0, 2.0);
    t._0 = 5;
//CHECK: ^ E30011
//CHECK: ^ left of '=' is not an l-value.
    return t._0;
}

func vectorLet() -> float
{
    let v = float4(0);
    v.x = 5;
//CHECK:^ E30011
//CHECK:^ left of '=' is not an l-value.
    return v.x;
}

func matrixElevenLet() -> float
{
    let m = float4x4(0);
    m._11 = 1;
//CHECK:  ^ E30011
//CHECK:  ^ left of '=' is not an l-value.
    return m[0][0];
}

func tupleMultiElementLet() -> float
{
    let t = makeTuple(1.0, 2.0);
    t._0_1 = makeTuple(3.0, 4.0);
//CHECK:   ^ E30011
//CHECK:   ^ left of '=' is not an l-value.
    return t._0;
}

func getMatrix() -> float4x4
{
    return float4x4(0);
}

func matrixRValue()
{
    getMatrix()._m00 = 1;
//CHECK:             ^ E30011
//CHECK:             ^ left of '=' is not an l-value.
}

func writeOut(x : out float)
{
    x = 1;
}

func addInOut(x : inout float)
{
    x += 1;
}

func matrixLetOutArg() -> float
{
    let m = float4x4(0);
    writeOut(m._m00);
//CHECK:       ^^^^ E30047
//CHECK:       ^^^^ argument passed to parameter '0' must be l-value.
    return m[0][0];
}

func tupleLetInOutArg() -> float
{
    let t = makeTuple(1.0, 2.0);
    addInOut(t._0);
//CHECK:       ^^ E30047
//CHECK:       ^^ argument passed to parameter '0' must be l-value.
    return t._0;
}

func matrixLetCompoundAssign() -> float
{
    let m = float4x4(0);
    m._m00 += 1;
/*CHECK:
      ^^^^ E30047
      ^^^^ argument passed to parameter '0' must be l-value.
*/
    m._11++;
/*CHECK:
      ^^^ E30047
      ^^^ argument passed to parameter '0' must be l-value.
*/
    return m[0][0];
}

func matrixVarDuplicates() -> float
{
    var m = float4x4(0);
    m._m00_m00 = float2(1, 2);
//CHECK:       ^ E30011
//CHECK:       ^ left of '=' is not an l-value.
    return m[0][0];
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    matrixRValue();
    outputBuffer[0] = matrixLet() + matrixConstParam(float4x4(0)) + tupleLet() + vectorLet() +
                      matrixElevenLet() + tupleMultiElementLet() + matrixLetOutArg() +
                      tupleLetInOutArg() + matrixLetCompoundAssign() + matrixVarDuplicates();
}
