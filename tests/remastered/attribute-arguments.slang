//TEST:SIMPLE(diag=CHECK):

// `[SystemValue(...)]` takes the name of a system value as a string, and optionally an
// index as an integer. `[InterpolationMode(...)]` takes the name of one of the
// interpolation modes as a string. The test checks that the parser reports each kind of
// wrong argument, with one parameter for each kind:
//
// - `first` gives `[SystemValue(...)]` a name that is not a string.
// - `second` gives it no argument.
// - `third` gives it an index that is not an integer.
// - `fourth` gives `[InterpolationMode(...)]` a name that is not the name of an
//   interpolation mode.
// - `fifth` gives it a name that is not a string.
//
// Each annotation below has two lines, because the test runner counts the label of the
// primary span of an error as a diagnostic of its own when the label differs from the
// message of the error.
//
// This test is for the legacy front end, whose parser reads the two attributes as forms
// of the legacy language.

func readInputs(
    [SystemValue(3)] first : float4,
/*CHECK:
     ^^^^^^^^^^^ E31008
     ^^^^^^^^^^^ E31008
*/
    [SystemValue] second : float4,
/*CHECK:
     ^^^^^^^^^^^ E31001
     ^^^^^^^^^^^ E31001
*/
    [SystemValue("Target", "one")] third : float4,
/*CHECK:
     ^^^^^^^^^^^ E31007
     ^^^^^^^^^^^ E31007
*/
    [InterpolationMode("smooth")] fourth : float4,
/*CHECK:
     ^^^^^^^^^^^^^^^^^ E31011
     ^^^^^^^^^^^^^^^^^ E31011
*/
    [InterpolationMode(2)] fifth : float4)
/*CHECK:
     ^^^^^^^^^^^^^^^^^ E31008
     ^^^^^^^^^^^^^^^^^ E31008
*/
    -> float4
{
    return first + second + third + fourth + fifth;
}
