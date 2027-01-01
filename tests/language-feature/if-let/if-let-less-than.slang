//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Foo
{
    var id : uint;
}

struct Bar
{
    var value : uint;
}

func testLessThan(opt : Optional<Foo>, threshold : uint) -> int
{
    if (let foo = opt)
    {
        if (foo.id < threshold)
            return 1;
        else
            return 2;
    }
    return 0;
}

func testLessThanEqual(opt : Optional<Foo>, threshold : uint) -> int
{
    if (let foo = opt)
    {
        if (foo.id <= threshold)
            return 1;
        else
            return 2;
    }
    return 0;
}

func testGreaterThan(opt : Optional<Foo>, threshold : uint) -> int
{
    if (let foo = opt)
    {
        if (foo.id > threshold)
            return 1;
        else
            return 2;
    }
    return 0;
}

func testParenthesizedLessThan(opt : Optional<Foo>, threshold : uint) -> int
{
    if (let foo = opt)
    {
        if ((foo.id) < threshold)
            return 1;
        else
            return 2;
    }
    return 0;
}

func testNestedIfLet(optFoo : Optional<Foo>, optBar : Optional<Bar>) -> int
{
    if (let foo = optFoo)
    {
        if (let bar = optBar)
        {
            // Nested if-let: both foo and bar should be in scope
            if (foo.id < bar.value)
                return 1;
            else if (bar.value < foo.id)
                return 2;
            else
                return 3;
        }
        return 4;
    }
    return 0;
}

func testNestedIfLetChained(opt1 : Optional<Foo>, opt2 : Optional<Foo>, threshold : uint) -> int
{
    if (let a = opt1)
    {
        if (let b = opt2)
        {
            // Both a.id and b.id with < operator
            if (a.id < threshold && b.id < threshold)
                return 1;
            else
                return 2;
        }
    }
    return 0;
}

[shader("compute")]
[numthreads(6, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var opt : Optional<Foo>;
    opt = Foo(5);

    var result : int = 0;
    switch (dispatchThreadID.x)
    {
    case 0:
        // foo.id (5) < 10, should return 1
        // CHECK: 1
        result = testLessThan(opt, 10);
        break;
    case 1:
        // foo.id (5) < 3, should return 2 (not less)
        // CHECK: 2
        result = testLessThan(opt, 3);
        break;
    case 2:
        // foo.id (5) <= 5, should return 1
        // CHECK: 1
        result = testLessThanEqual(opt, 5);
        break;
    case 3:
        // foo.id (5) > 3, should return 1
        // CHECK: 1
        result = testGreaterThan(opt, 3);
        break;
    case 4:
        // Nested if-let: foo.id (5) < bar.value (10), should return 1
        // CHECK: 1
        {
            var optBar : Optional<Bar>;
            optBar = Bar(10);
            result = testNestedIfLet(opt, optBar);
        }
        break;
    case 5:
        // Nested if-let chained: a.id (5) < 10 && b.id (3) < 10, should return 1
        // CHECK: 1
        {
            var opt2 : Optional<Foo>;
            opt2 = Foo(3);
            result = testNestedIfLetChained(opt, opt2, 10);
        }
        break;
    }

    outputBuffer[dispatchThreadID.x] = result;
}
