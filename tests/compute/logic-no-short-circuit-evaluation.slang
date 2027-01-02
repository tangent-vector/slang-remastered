// TODO: Remove `no-downstream-validation` when DXC accepts the output. `-capability hlsl_2018` makes `slangc` emit `&&` and `||` on vectors, and DXC rejects this for HLSL 2021 (the default).
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK): -output-using-type -xslang -Wno-30056

// Testnig logical-AND, logical-OR and ternary operator with non-scalar operands

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

@Strand var result : int = 0;

func assignFunc(index : int) -> bool2
{
    result += 10;
    return bool2(true);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var index : int = dispatchThreadID.x;

    // No short-circuiting for vector types

    //SM5:(all({{.*}}&&
    //HLSL2018:(all({{.*}}&&
    //SM6:(all(and(
    //WGS:(all((select(vec2<bool>(false),
    //MTL:(all({{.*}}&&
    if (all(bool2(index >= 1) && assignFunc(index)))
    {
        result++;
    }

    // Intentionally using non-boolean type for testing.

    //SM5:(all({{.*}}||
    //HLSL2018:(all({{.*}}||
    //SM6:(or(vector<bool,2>(
    //WGS:(select({{.*}}, vec2<bool>(true), vec2<bool>(
    //MTL:(all(bool2({{.*}}||
    if (all(int2(int(index >= 2)) || !assignFunc(index)))
    {
        result++;
    }

    //SM5:(all({{.*}}?{{.*}}:
    //HLSL2018:(all({{.*}}?{{.*}}:
    //SM6:(all(select(
    //WGS:(all((select(vec2<bool>(false),
    //MTL:(all(select(bool2(false)
    if (all(bool2(index >= 3) ? assignFunc(index) : bool2(false)))
    {
        result++;
    }

    outputBuffer[index] = result;

    //CHK:30
    //CHK-NEXT:31
    //CHK-NEXT:32
    //CHK-NEXT:33
}
