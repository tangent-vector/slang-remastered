//TEST:SIMPLE(diag=CHECK):

// Checks that a `ref` accessor cannot return an l-value that has no single address. The
// program can assign to such an l-value, so semantic checking accepts it, and the error comes
// from the step that needs the address.

struct Holder
{
    var vector : float4;
    var stored : int;

    property viaSetter : int
    {
        get { return stored; }
        set { stored = newValue; }
    }

    // Two components of a vector are two locations.
    property components : float2
    {
        get { return vector.xz; }

        [mutating]
        ref { return vector.xz; }
//CHECK:                    ^^ the form of this l-value is not valid as the result of a `ref` accessor
//CHECK:                    ^^ this l-value has no single address that a `ref` accessor can return
    }

    // A property that has only `get` and `set` has no location to hand out.
    property forwarded : int
    {
        get { return stored; }

        [mutating]
        ref { return viaSetter; }
//CHECK:             ^^^^^^^^^ the form of this l-value is not valid as the result of a `ref` accessor
//CHECK:             ^^^^^^^^^ this l-value has no single address that a `ref` accessor can return
    }
}
