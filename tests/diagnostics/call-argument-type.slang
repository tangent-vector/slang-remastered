//TEST:SIMPLE(diag=CHK):
// call function with wrong argument type

struct A {}
struct B {}

func f(a : A) {}
func g(b : B)
{
	f(b);
/*CHK:
   ^ type mismatch in expression
   ^ expected an expression of type 'A', got 'B'
*/
}
