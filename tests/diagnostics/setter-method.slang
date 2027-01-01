// setter-method.slang

//TEST:SIMPLE(diag=diag):

// Make sure we provide a user a diagnostic if they
// try to declare a setter method without `mutating`
// (even if we don't support `mutating` yet).

struct Sphere
{
    var center : float3;
    var radius : float;

    func setCenter(value : float3)
    {
        center = value;
//diag: ^^^^^^ attempting to assign to a const variable or immutable member; use '[mutating]' attribute on the containing method to allow modification
//diag:        ^ left of '=' is not an l-value
//diag:        ^ left of '=' is not an l-value.
    }

    func setRadius(value : float)
    {
        this.radius = value;
//diag:      ^^^^^^ attempting to assign to a const variable or immutable member; use '[mutating]' attribute on the containing method to allow modification
//diag:             ^ left of '=' is not an l-value
//diag:             ^ left of '=' is not an l-value.
    }
}
