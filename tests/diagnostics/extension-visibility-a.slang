// extension-visibility-a.slang

public interface IThing
{
	public func getValue() -> int;
}

// Note: not implementing the interface here!
public struct MyThing
{
	public var value : int;
}

public func helper<T : IThing>(thing : T) -> int
{
	return thing.getValue();
}
