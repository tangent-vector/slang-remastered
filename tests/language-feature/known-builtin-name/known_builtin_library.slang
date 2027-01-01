// All three spellings must produce the same integer-valued IR decoration.
enum BuiltinRole
{
    Append = 0,
}

[KnownBuiltin("GeometryStreamAppend")]
public func fromName(value : uint) -> uint
{
    return value + 1;
}

[KnownBuiltin(0)]
public func fromInteger(value : uint) -> uint
{
    return value + 2;
}

[KnownBuiltin(BuiltinRole.Append)]
public func fromEnum(value : uint) -> uint
{
    return value + 3;
}
