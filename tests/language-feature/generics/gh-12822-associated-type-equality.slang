//TEST:SIMPLE:

// A module-scope generic application used to compare the still-symbolic `Container.Element`
// projection with `ConcreteElement`. Exercise the declaration contexts in which type syntax can
// request the same concrete requirement witness before whole-conformance checking happens to run.

interface IHasElement
{
    associatedtype Element;
}

struct ConcreteElement {}

struct Container : IHasElement
{
    typealias Element = ConcreteElement;
}

struct RequiresConcreteElement<T : IHasElement>
    where T.Element == ConcreteElement
{}

param globalValue : RequiresConcreteElement<Container>;

struct Aggregate
{
    var field : RequiresConcreteElement<Container>;
}

typealias ConcreteRequirement = RequiresConcreteElement<Container>;
param aliasValue : ConcreteRequirement;

func makeRequirement() -> RequiresConcreteElement<Container>
{
    return RequiresConcreteElement<Container>();
}

func consumeRequirement(value : RequiresConcreteElement<Container>) {}

struct ExtendedContainer {}

extension ExtendedContainer : IHasElement
{
    typealias Element = ConcreteElement;
}

param extendedValue : RequiresConcreteElement<ExtendedContainer>;
