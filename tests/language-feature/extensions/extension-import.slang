// extension-import.slang

// Confirm that visibility of extensions through `import` is working.

//TEST:SIMPLE:

import extension_import_helper;

func test<T : IThing>(value : T) -> float
{
	return value.getValue();
}

func id(x : float) -> float
{
	return test(x);
}