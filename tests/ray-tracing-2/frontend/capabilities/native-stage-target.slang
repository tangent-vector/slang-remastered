//TEST:SIMPLE: -entry main -target spirv -no-codegen

// A shared stage requirement does not enable native miss entry points on Metal.
[require(miss)]
func missOnlyHelper() {}

[shader("miss")]
entry_point main()
/*METAL:
     ^^^^ unavailable features in entry point
*/
{
    missOnlyHelper();
}
