// extension-visibility-b.slang

import extension_visibility_a;

public extension MyThing : IThing
{
	public func getValue() -> int { return value; }	
}
