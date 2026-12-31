#language slang remastered
module enums;

// An enum becomes an enum type whose tag type is `Int`. A case has no instruction of
// its own: a use of a case is the number of the cases before it in its enum, as a value
// of the enum.

enum Color { red, green, blue }

func favorite() -> Color
{
    return Color.green;
}

func chosen(warm : Bool) -> Color
{
    let cool = Color.blue;
    return warm ? Color.red : cool;
}
