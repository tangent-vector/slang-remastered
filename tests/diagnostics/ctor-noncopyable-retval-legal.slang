//TEST:SIMPLE(filecheck=CHECK):

// Test to catch compilation time errors with return values in constructors within a NonCopyable struct.
// A constructor from the callsite's point of view is a function that returns the struct type.
// A constructor from the inside the body is treated as a function that modifies `this` and not return.

// In the following test-cases where the constructor either returns an expr or no value,
// within a condition for early exit or not, it automatically gets resolved as
// return *this; or return;

[__NonCopyableType] struct S
{
    var v : float;    
}

[__NonCopyableType] struct S1 : S
{
    init()
    {
        this.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return this;
    }
}

[__NonCopyableType] struct S4 : S
{
    init(u : float)
    {
        if (u != 0)
        {
            this.v = u;
            // CHECK-NOT: ([[# @LINE+1]]): error
            return this;
        }
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

[__NonCopyableType] struct S2 : S
{
    init()
    {
        var t : S2;
        t.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

[__NonCopyableType] struct S5 : S
{
    init(u : float)
    {
        if (u != 0)
        {
            var t : S5;
            t.v = u;
            // CHECK-NOT: ([[# @LINE+1]]): error
            return;
        }
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

[__NonCopyableType] struct S3 : S
{
    init()
    {
        var t : S3;
        t.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return t;
    }
}

[__NonCopyableType] struct S6 : S
{
    init(u : float)
    {
        if (u != 0)
        {
            var t : S6;
            t.v = u;
            // CHECK-NOT: ([[# @LINE+1]]): error
            return t;
        }
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

func main()
{
    var s1 : S1;
    var s2 : S2;
    var s3 : S3;
    var s4 : S4 = S4(0);
    var s5 : S5 = S5(0);
    var s6 : S6 = S6(0);
}
