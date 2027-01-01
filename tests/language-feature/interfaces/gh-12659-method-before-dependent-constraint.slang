//TEST:INTERPRET(filecheck=CHECK):

// Regression test for https://github.com/shader-slang/slang/issues/12659.
// Computing `Context`'s inheritance for a method signature must not eagerly check
// an unrelated associated-type bound while that computation is incomplete.

interface IContext
{
    func getValue() -> int;
}

interface IConsumer<T> where T : IContext
{
    func consume(context : T) -> int;
}

interface ILayout
{
    associatedtype Context : IContext;
    func getContext() -> Context;
    func getConsumer() -> IConsumer<Context>;
    associatedtype Consumer : IConsumer<Context>;
}

// The declarations above reproduce the original re-entrant check. The concrete conformances and
// generic call below also verify that the accepted interface produces usable witnesses for both
// `Context : IContext` and `IConsumer<Context>`.
struct ContextImpl : IContext
{
    var value : int;
    func getValue() -> int { return value; }
}

struct ConsumerImpl : IConsumer<ContextImpl>
{
    func consume(context : ContextImpl) -> int { return context.getValue(); }
}

struct LayoutImpl : ILayout
{
    typealias Context = ContextImpl;
    typealias Consumer = ConsumerImpl;

    var context : ContextImpl;

    func getContext() -> ContextImpl { return context; }

    func getConsumer() -> IConsumer<ContextImpl>
    {
        var consumer : ConsumerImpl;
        return consumer;
    }
}

func useLayout<T : ILayout>(layout : T) -> int
{
    return layout.getConsumer().consume(layout.getContext());
}

func main()
{
    var layout : LayoutImpl;
    layout.context.value = 42;

    // CHECK: 42
    printf("%d\n", useLayout(layout));
}
