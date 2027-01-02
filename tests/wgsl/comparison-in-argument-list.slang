//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

// WGSL template-list discovery treats `ident <` as the start of a template list when a `>` or
// `>=` follows later in the same comma-separated list, so an argument list such as
// `f(a < b, a > b)` parses as `f(a<b, a> b)` and the shader is rejected (#13566). The WGSL
// emitter wraps every relational comparison in parentheses so that argument lists stay
// unambiguous.

//TEST_INPUT:ubuffer(data=[1.0 2.0 1.0], stride=4):name=floatInput
param floatInput : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[2], stride=4):name=intInput
param intInput : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Flags
{
    var first : bool;
    var second : bool;
}

func encode(x : bool, y : bool) -> int
{
    return (x ? 2 : 0) + (y ? 1 : 0);
}

[noinline]
func pick(x : bool, y : bool) -> int
{
    return encode(x, y);
}

[noinline]
func compareInConstructor(a : float, b : float) -> bool2
{
    // WGSL-DAG: vec2<bool>((a{{[_0-9]+}} < b{{[_0-9]+}}), (a{{[_0-9]+}} > b{{[_0-9]+}}))
    return bool2(a < b, a > b);
}

[noinline]
func compareInCall(a : float, b : float) -> int
{
    // WGSL-DAG: pick{{[_0-9]+}}((a{{[_0-9]+}} < b{{[_0-9]+}}), (a{{[_0-9]+}} >= b{{[_0-9]+}}))
    return pick(a < b, a >= b);
}

[noinline]
func compareWithLiteral(i : int) -> int
{
    // WGSL-DAG: pick{{[_0-9]+}}((i{{[_0-9]+}} < i32(2)), (i{{[_0-9]+}} > i32(2)))
    return pick(i < 2, i > 2);
}

// An initializer list is lowered to a call of the struct's synthesized constructor.
[noinline]
func compareInInitializerList(a : float, b : float) -> Flags
{
    // WGSL-DAG: Flags{{[_0-9a-z]+}}((a{{[_0-9]+}} < b{{[_0-9]+}}), (a{{[_0-9]+}} > b{{[_0-9]+}}))
    var f : Flags = Flags(a < b, a > b);
    return f;
}

// WGSL has no vector `&&`/`||`, so the emitter lowers them to `select(...)` argument lists with
// the right-hand operand first. The operands are ordered so that a `<` precedes a `>`/`>=` there.
[noinline]
func compareInVectorAnd(u : float2, v : float2, w : float2) -> bool2
{
    // WGSL-DAG: select(vec2<bool>(false), (u{{[_0-9]+}} < w{{[_0-9]+}}), (u{{[_0-9]+}} >= v{{[_0-9]+}}))
    return bool2((u >= v) && (u < w));
}

[noinline]
func compareInVectorOr(u : float2, v : float2, w : float2) -> bool2
{
    // WGSL-DAG: select((u{{[_0-9]+}} < w{{[_0-9]+}}), vec2<bool>(true), (u{{[_0-9]+}} > v{{[_0-9]+}}))
    return bool2((u > v) || (u < w));
}

// A bare comparison followed by a list `,` is the shape that lets its `<` pair with a later `>`.
// The pattern matches a spaced relational operator (the emitter prints ` op `, which excludes
// `vec2<bool>` and `->`) whose right-hand operand, skipping up to two levels of nested
// parentheses, runs into a `,`. It has its own run so that it scans the whole output rather
// than only the text after the last WGSL-DAG match.
// NOBARE-NOT: {{ (<|>|<=|>=) ([^,;()]|\(([^()]|\([^()]*\))*\))+, }}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : float = floatInput[0];
    var b : float = floatInput[1];
    var c : float = floatInput[2];
    var u : float2 = float2(a, b);
    var v : float2 = float2(c, a);

    var ctor : bool2 = compareInConstructor(a, c);
    var flags : Flags = compareInInitializerList(a, c);
    var vecAnd : bool2 = compareInVectorAnd(u, v, float2(b, b));
    var vecOr : bool2 = compareInVectorOr(u, v, float2(c, b + 1.0));

    // Operands are chosen so that swapping `<` with `<=`, or `>` with `>=`, changes the result.
    // BUF: 0
    outputBuffer[0] = encode(ctor.x, ctor.y);
    // BUF-NEXT: 1
    outputBuffer[1] = compareInCall(a, c);
    // BUF-NEXT: 0
    outputBuffer[2] = compareWithLiteral(intInput[0]);
    // BUF-NEXT: 0
    outputBuffer[3] = encode(flags.first, flags.second);
    // BUF-NEXT: 2
    outputBuffer[4] = encode(vecAnd.x, vecAnd.y);
    // BUF-NEXT: 1
    outputBuffer[5] = encode(vecOr.x, vecOr.y);
}
