//TEST:SIMPLE:
// test that we can `typedef` a type

typealias F32 = float;

func foo() -> F32
{
	var x : float = 123.0;
	return x;
}

func bar() -> float
{
	return foo();
}
