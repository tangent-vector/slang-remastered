//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute
//TEST:SIMPLE(diag=CHECK_IGNORE_CAPS,exit-code=0): -target spirv -entry computeMain -stage compute -ignore-capabilities

[shader("compute")]
[require(spirv, hlsl)]
/*CHECK:
 ^^^^^^^ disallowed capability
 ^^^^^^^ 'require' resolves into a disallowed `Invalid` Capability.
*/
entry_point computeMain()
{

}
