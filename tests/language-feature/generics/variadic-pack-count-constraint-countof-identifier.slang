//TEST:SIMPLE:

struct countof
{
}

func ordinaryIdentifierNamedCountofRight<T>() where T == countof
{
}

func ordinaryIdentifierNamedCountofLeft<T>() where countof == T
{
}

func test()
{
    ordinaryIdentifierNamedCountofRight<countof>();
    ordinaryIdentifierNamedCountofLeft<countof>();
}
