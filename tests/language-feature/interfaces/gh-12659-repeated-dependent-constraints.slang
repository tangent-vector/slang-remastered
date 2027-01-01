//TEST:INTERPRET(filecheck=CHECK):

// Regression test for https://github.com/shader-slang/slang/issues/12659.
// Resolving the first dependent bound must not eagerly check the second bound while
// `Context`'s inheritance information is incomplete.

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
    associatedtype First : IConsumer<Context>;
    associatedtype Second : IConsumer<Context>;

    func getContext() -> Context;
    func getFirst() -> First;
    func getSecond() -> Second;
}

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
    typealias First = ConsumerImpl;
    typealias Second = ConsumerImpl;

    var context : ContextImpl;

    func getContext() -> ContextImpl { return context; }
    func getFirst() -> ConsumerImpl { return ConsumerImpl(); }
    func getSecond() -> ConsumerImpl { return ConsumerImpl(); }
}

func useLayout<T : ILayout>(layout : T) -> int
{
    var context : T.Context = layout.getContext();
    return layout.getFirst().consume(context) + layout.getSecond().consume(context);
}

func main()
{
    var layout : LayoutImpl;
    layout.context.value = 21;

    // CHECK: 42
    printf("%d\n", useLayout(layout));
}
