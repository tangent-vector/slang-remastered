//TEST:SIMPLE(diag=CHECK): -target spirv -entry main2 -stage compute
//TEST:SIMPLE(diag=CHECK_IGNORE_CAPS,exit-code=0): -target spirv -entry main2 -stage compute -ignore-capabilities

[require(spvShaderClockKHR)]
func leafFunc1() {}

[require(spvShaderNonUniform)]
func leafFunc2() {}
/*CHECK:
     ^^^^^^^^^ see definition of 'leafFunc2'
*/

func caller()
{
    leafFunc1();
    leafFunc2();
/*CHECK:
    ^^^^^^^^^ see using of 'leafFunc2'
*/
}

[require(spirv, shaderclock)]
func main1()
/*CHECK:
     ^^^^^ undeclared capability used
     ^^^^^ 'main1' uses undeclared capability 'spvShaderNonUniform'
*/
{
    caller(); // Error, shaderclock does not imply spvShaderNonUniform.
/*CHECK:
    ^^^^^^ see using of 'caller'
*/
}


[shader("compute")]
[require(spirv, shaderclock)]
entry_point main2()
{
    leafFunc1(); // OK, shaderclock implies spvShaderClockKHR.
}
