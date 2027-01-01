//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv -entry main -stage compute
//TEST:SIMPLE(diag=CHECK_IGNORE_CAPS,exit-code=0): -target spirv -entry main -stage compute -ignore-capabilities
// non-exhaustive: many repeated cascading notes (10+) for capability errors

// Check that a non-static member method implictly requires capabilities
// defined in ThisType.

[require(hlsl)]
struct Type
/*CHECK:
       ^^^^ see definition of 'Type'
*/
{
    var member : int;
    [require(glsl)]
    [mutating]
    func f()
//CHECK: ^ dependencies not compatible on target
//CHECK: ^ 'f' has dependencies that are not compatible on the required compilation target 'glsl'.
    {
    }

    [require(glsl)]
    static func f1()
    {
    }
}

[shader("compute")]
entry_point main()
{}
