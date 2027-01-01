// sizeof.slang

//TEST:SIMPLE(diag=CHECK):

func func() -> int
{
    return sizeof(func);
//CHECK:   ^^^^^^ invalid sizeof argument
//CHECK:   ^^^^^^ argument to sizeof is invalid
}
