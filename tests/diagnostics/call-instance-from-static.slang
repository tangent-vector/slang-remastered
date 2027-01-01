// call-instance-from-static.slang

// Test that calling an instance method from a static method is an error.

//TEST:SIMPLE(diag=diag):-target spirv -entry main -stage compute

struct Test
{
	func instanceMethod()
	{}

	static func staticMethod()
	{
		instanceMethod();
/*diag:
  ^^^^^^^^^^^^^^ type cannot refer to non-static member
  ^^^^^^^^^^^^^^ type 'Test' cannot be used to refer to non-static member 'instanceMethod'
*/
	}
}

[shader("compute")]
entry_point main()
{
	Test.staticMethod();
}
