//TEST:INTERPRET(filecheck=CHECK):

// Regression test for resolving `This` inside a derived interface. The derived
// interface's own `This` declaration should shadow inherited `This.This`
// candidates from base-interface facets.

interface IBase
{
    func cloneBase() -> This;
}

interface IDerived : IBase
{
    func cloneDerived() -> This;
    func getValue() -> int;
}

interface IGrandDerived : IDerived
{
    func cloneGrandDerived() -> This;
}

struct Impl : IGrandDerived
{
    func cloneBase() -> Impl
    {
        return this;
    }

    func cloneDerived() -> Impl
    {
        return this;
    }

    func cloneGrandDerived() -> Impl
    {
        return this;
    }

    func getValue() -> int
    {
        return 29;
    }
}

interface ILeftBase
{
    func cloneLeft() -> This;
}

interface IRightBase
{
    func cloneRight() -> This;
}

interface IDiamond : ILeftBase, IRightBase
{
    func cloneDiamond() -> This;
    func getDiamondValue() -> int;
}

struct DiamondImpl : IDiamond
{
    func cloneLeft() -> DiamondImpl
    {
        return this;
    }

    func cloneRight() -> DiamondImpl
    {
        return this;
    }

    func cloneDiamond() -> DiamondImpl
    {
        return this;
    }

    func getDiamondValue() -> int
    {
        return 41;
    }
}

func readDerived<T : IDerived>(value : T) -> int
{
    return value.cloneDerived().getValue() + value.cloneBase().getValue();
}

func readGrandDerived<T : IGrandDerived>(value : T) -> int
{
    return value.cloneGrandDerived().getValue() + value.cloneDerived().getValue() +
           value.cloneBase().getValue();
}

func readDiamond<T : IDiamond>(value : T) -> int
{
    return value.cloneLeft().cloneRight().cloneDiamond().getDiamondValue();
}

func main()
{
    var value : Impl;
    printf("%d\n", readDerived(value));
    // CHECK: 58

    printf("%d\n", readGrandDerived(value));
    // CHECK: 87

    var diamond : DiamondImpl;
    printf("%d\n", readDiamond(diamond));
    // CHECK: 41
}
