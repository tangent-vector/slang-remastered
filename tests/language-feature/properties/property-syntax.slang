// property-syntax.slang

// Confirm that property syntax is parsed correctly.

//TEST:SIMPLE:

struct Data
{
    var _a : int;
    var _b : int;

    // Traditional syntax
	property a : int
	{
		get { return _a; }
		set(newValue : int) { _a = newValue; }
	}

	// "Modern" syntax
	property b : int
	{
		get { return _b; }
		set(newValue : int) { _a = newValue; }
	}
}

func test(d : Data) -> int
{
	return d.a + d.b;
}
