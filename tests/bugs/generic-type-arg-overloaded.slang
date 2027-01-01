// generic-type-arg-overloaded.slang

//TEST:SIMPLE(diag=diag):

// Regression test to confirm that type checker
// doesn't crash when an overloaded identifier
// is used as a generic type argument.

interface IThing { func getVal() -> int; }

struct Stuff : IThing { func getVal() -> int { return 1; } }
//diag:^^^^^ see previous declaration of 'Stuff'
//diag:^^^^^ candidate: struct Stuff

// Conflicting declaration:
struct Stuff {}
//diag:^^^^^ conflicting declaration
//diag:^^^^^ declaration of 'Stuff' conflicts with existing declaration
//diag:^^^^^ candidate: struct Stuff

func util<T : IThing>() -> int { return 1; }

struct G {}
func nonGeneric() -> int { return 2; }

func test() -> int
{
	// This call should note the ambiguity,
	// rather than crash.
	//
	return util<Stuff>()
//diag:      ^^^^^ ambiguous reference to 'Stuff'

	// Adding an extra call to also test the
	// case of trying to speicalize something
	// like a generic when it isn't one.
	//
		+ nonGeneric<G>();
/*diag:
    ^^^^^^^^^^ expected a generic when using '<...>'
    ^^^^^^^^^^ expected a generic when using '<...>' (found: '() -> int')
*/
}
