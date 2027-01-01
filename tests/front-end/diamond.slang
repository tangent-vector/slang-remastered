// diamond.slang

//TEST:SIMPLE:

// Test to confirm that Slang can handle a "diamond"
// multiple inheritance pattern between interfaces,
// without having lookup ambiguity issues at use
// sites.

interface A { func getA() -> float; }

interface B : A {}

interface C : A {}

interface D : B, C {}

func doIt<T : D>(value : T) -> float
{
	return value.getA();
}

struct Thing : D
{
	func getA() -> float { return 0.0f; }
}

func test() -> float
{
	var thing : Thing;
	return doIt(thing);
}