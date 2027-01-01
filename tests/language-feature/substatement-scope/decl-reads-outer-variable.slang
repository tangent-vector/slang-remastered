//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// A declaration written as the unbraced substatement of a statement is scoped
// to that substatement, exactly as if the substatement were enclosed in braces.
// A reference to the same name before or after the statement therefore reads
// the outer variable, here the parameter `i`. See shader-slang/slang#14118 and
// shader-slang/slang#12266.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func readBeforeIf(i : int, c : bool) -> int
{
    var value : int = 0;
    {
        value = i;
        if (c) var i : int = 1;
    }
    return value;
}

func readBeforeElse(i : int, c : bool) -> int
{
    var value : int = 0;
    {
        value = i;
        if (c) {} else var i : int = 1;
    }
    return value;
}

func readBeforeWhile(i : int, c : bool) -> int
{
    var value : int = 0;
    {
        value = i;
        while (c) var i : int = 1;
    }
    return value;
}

func readBeforeDoWhile(i : int, c : bool) -> int
{
    var value : int = 0;
    {
        value = i;
        do var i : int = 1; while (c);
    }
    return value;
}

func readAfterIf(i : int, c : bool) -> int
{
    if (c) var i : int = 1;
    return i;
}

func readAfterElse(i : int, c : bool) -> int
{
    if (c) {} else var i : int = 1;
    return i;
}

func readAfterDoWhile(i : int, c : bool) -> int
{
    do var i : int = 1; while (c);
    return i;
}

func readAfterFor(i : int) -> int
{
    for (var k : int = 0; k < 2; ++k) var i : int = k;
    return i;
}

func readAfterDefer(i : int) -> int
{
    var value : int = 0;
    {
        defer var i : int = 1;
        value = i;
    }
    return value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = readBeforeIf(10, true);
    outputBuffer[1] = readBeforeElse(11, false);
    outputBuffer[2] = readBeforeWhile(12, false);
    outputBuffer[3] = readBeforeDoWhile(13, false);
    outputBuffer[4] = readAfterIf(14, true);
    outputBuffer[5] = readAfterElse(15, false);
    outputBuffer[6] = readAfterDoWhile(16, false);
    outputBuffer[7] = readAfterFor(17);
    outputBuffer[8] = readAfterDefer(18);
}

// CHECK: {{^}}10{{$}}
// CHECK-NEXT: {{^}}11{{$}}
// CHECK-NEXT: {{^}}12{{$}}
// CHECK-NEXT: {{^}}13{{$}}
// CHECK-NEXT: {{^}}14{{$}}
// CHECK-NEXT: {{^}}15{{$}}
// CHECK-NEXT: {{^}}16{{$}}
// CHECK-NEXT: {{^}}17{{$}}
// CHECK-NEXT: {{^}}18{{$}}
