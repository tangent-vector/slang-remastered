//TEST:INTERPRET(filecheck=CHECK):

enum ByteTag : uint8_t
{
    One = 1,
    Two = 2,
}

func main()
{
    var signedValue : int = 2;
    var fromSignedValue : ByteTag = ByteTag(signedValue);

    var narrowSignedValue : int16_t = 1;
    var fromNarrowSignedValue : ByteTag = ByteTag(narrowSignedValue);

    printf("%u\n", uint(fromSignedValue));
    printf("%u\n", uint(fromNarrowSignedValue));
}

// CHECK: 2
// CHECK: 1
