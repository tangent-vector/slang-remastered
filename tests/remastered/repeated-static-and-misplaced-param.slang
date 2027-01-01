//TEST:SIMPLE(diag=CHECK):

// The keyword `static` and a rate that stands for it, such as `@Strand`, can be written
// together on one variable, in either order. The test checks that the compiler reports a
// second `static` keyword, and a second rate, whichever of the two comes first. It also
// checks that the compiler reports a `param` declaration inside a function, and names
// the keyword `param` in the report.
//
// Each annotation below has two lines, because the test runner counts the label of the
// primary span of an error as a diagnostic of its own when the label differs from the
// message of the error.
//
// This test is for the legacy front end, whose parser reads a rate and a `param`
// declaration as modifiers of the legacy language.

static static var first : int = 1;
/*CHECK:
       ^^^^^^ E31202
       ^^^^^^ E31202
*/

@Strand static static var second : int = 2;
/*CHECK:
               ^^^^^^ E31202
               ^^^^^^ E31202
*/

static @Strand static var third : int = 3;
/*CHECK:
               ^^^^^^ E31202
               ^^^^^^ E31202
*/

@Strand @Strand var fourth : int = 4;
/*CHECK:
         ^^^^^^ E31202
         ^^^^^^ E31202
*/

func getSum() -> int
{
    param scale : int;
/*CHECK:
          ^^^^^ modifier 'param' is not allowed here
          ^^^^^ E31201
*/
    return (first + second + third + fourth) * scale;
}
