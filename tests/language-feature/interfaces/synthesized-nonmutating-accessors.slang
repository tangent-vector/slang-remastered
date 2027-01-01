//TEST:SIMPLE: -no-codegen

// Differing value and index types force property and subscript wrapper synthesis. Both concrete
// setters are genuinely nonmutating, so this test prevents the invalid-receiver diagnostics from
// being implemented by rejecting every synthesized `[nonmutating]` setter.

interface INonmutatingProperty
{
    property value : int
    {
        get;
        [nonmutating] set;
    }
}

struct ValidProperty : INonmutatingProperty
{
    property value : uint
    {
        get { return 0; }
        [nonmutating] set {}
    }
}

interface INonmutatingSubscript
{
    subscript(index : int) -> int
    {
        get;
        [nonmutating] set;
    }
}

struct ValidSubscript : INonmutatingSubscript
{
    var data : RWStructuredBuffer<int>;

    subscript(index : uint) -> uint
    {
        get { return data[index]; }
        [nonmutating] set { data[index] = newValue; }
    }
}
