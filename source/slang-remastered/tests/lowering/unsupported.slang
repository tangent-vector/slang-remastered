#language slang remastered
module unsupported;

// Lowering reports a declaration that it cannot lower, and lowers the rest of the
// module.

enum Color
{
    case red;
}

interface Shape
{
}

func supported() -> Int
{
    return 1;
}
