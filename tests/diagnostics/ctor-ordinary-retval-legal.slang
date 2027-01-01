//TEST:SIMPLE(filecheck=CHECK):

// Test to catch compilation time errors with return values in constructors within an ordinary struct.
// A constructor from the callsite's point of view is a function that returns the struct type.
// A constructor from the inside the body is treated as a function that modifies `this` and not return.

// In the following test-cases where the constructor either returns an expr or no value,
// within a condition for early exit or not, it automatically gets resolved as
// this = t;
// return *this; or return;

struct S
{
    var v : float;
    init() { v = 0; }
}

struct S1a : S
{
    init()
    {
        this.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return this;
    }
}

struct S1b : S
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

struct S2a : S
{
    init()
    {
        var t : S2a;
        t.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

struct S2b : S
{
    init(u : float)
    {
        if (u != 0)
        {
            var t : S2b;
            t.v = u;
            // CHECK-NOT: ([[# @LINE+1]]): error
            return;
        }
        // CHECK-NOT: ([[# @LINE+1]]): error
        return;
    }
}

struct S3a : S
{
    init()
    {
        var t : S3a;
        t.v = 5;
        // CHECK-NOT: ([[# @LINE+1]]): error
        return t;
    }
}

struct S3b : S
{
    init(u : float)
    {
        if (u != 0)
        {
            var t : S3b;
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
    var S1a : S1a;
    var S2a : S2a;
    var S3a : S3a;
    var S1b : S1b = S1b(0);
    var S2b : S2b = S2b(0);
    var S3b : S3b = S3b(0);
}
