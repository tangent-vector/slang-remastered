//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute -warnings-as-errors all
//
// Verifies correct minimum integer decimal value handling as
// specified in docs/language-reference/expressions-literal.md.
//
// This test amends tests/front-end/integer-literal-types.slang.

enum IntegerLiteralType
{
    INT32 = 1,
    UINT32,
    INT64,
    UINT64,
    INTPTR,
    UINTPTR
}

[ForceInline] func getType(i : int) -> IntegerLiteralType { return IntegerLiteralType.INT32;   }
[ForceInline] func getType(i : uint) -> IntegerLiteralType { return IntegerLiteralType.UINT32;  }
[ForceInline] func getType(i : int64_t) -> IntegerLiteralType { return IntegerLiteralType.INT64;   }
[ForceInline] func getType(i : uint64_t) -> IntegerLiteralType { return IntegerLiteralType.UINT64;  }
[ForceInline] func getType(i : intptr_t) -> IntegerLiteralType { return IntegerLiteralType.INTPTR;  }
[ForceInline] func getType(i : uintptr_t) -> IntegerLiteralType { return IntegerLiteralType.UINTPTR; }

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    //CHECK: %main = OpFunction

    static_assert(IntegerLiteralType.INT32   == getType(-2147483648),            "minimum value of int32_t, no suffix");
    static_assert(IntegerLiteralType.INT64   == getType(-9223372036854775808),   "minimum value of int64_t, no suffix");

    static_assert(IntegerLiteralType.INT32   == getType(-2147483648L),           "minimum value of int32_t, 'L'");
    static_assert(IntegerLiteralType.INT64   == getType(-9223372036854775808L),  "minimum value of int64_t 'L'");

    static_assert(IntegerLiteralType.INT64   == getType(-2147483648LL),          "minimum value of int32_t 'LL'");
    static_assert(IntegerLiteralType.INT64   == getType(-9223372036854775808LL), "minimum value of int64_t 'LL'");

    static_assert(IntegerLiteralType.INTPTR  == getType(-9223372036854775808Z),  "minimum value of intptr_t 'Z'");

    // Special values related to folding prefix + (INT_MAX+1)
    static_assert(IntegerLiteralType.INT64   == getType(2147483648),                        "dec, no suffix: int64_t low bound");
    static_assert(IntegerLiteralType.INT32   == getType(-2147483648),                       "dec, no suffix: neg + int64_t low bound");
    static_assert(IntegerLiteralType.INT64   == getType(+2147483648),                       "dec, no suffix: plus + int64_t low bound");
    static_assert(IntegerLiteralType.INT64   == getType(~2147483648),                       "dec, no suffix: not + int64_t low bound");
}
