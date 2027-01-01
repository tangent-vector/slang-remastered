// interface-shader-param.slang

// Test using interface tops as top-level shader parameters
// (whether global, or on an entry point).

//TEST:COMPARE_COMPUTE(targets=all):

//TEST:COMPARE_COMPUTE(targets=vk):
// Passing, but: slang-test: Test context Slang session is leaking #5610

// First we will define some fake interfaces for testing.
// Let's pretend we are doing some kind of random number
// generation, so we need an interface for a generator.
//
interface IRandomNumberGenerator
{
    [mutating]
    func randomInt() -> int;
}

// We want each shader thread to have its own generator,
// so what we actually pass to the shader is a "strategy"
// for random number generation, which has the generator
// as its associated type.
//
interface IRandomNumberGenerationStrategy
{
    associatedtype Generator : IRandomNumberGenerator;

    func makeGenerator(seed : int) -> Generator;
}

// Finally, just to give us another interface type to pass
// in, we'll define an interface to modify the generated
// random number (e.g., to make them fit an expected
// distribution).
//
interface IModifier
{
    func modify(val : int) -> int;
}

// Let's define a subroutine that will use these interfaces
// to do something mildly interesting.
//
func test(
    seed : int,
    inStrategy : IRandomNumberGenerationStrategy,
    modifier : IModifier) -> int
{
    // HACK: The compiler currently has a problem with
    // looking up the conformance witness for `inStrategy`
    // to the `IRandomNumberGenreationStrategy` interface,
    // because it requires creating an `ExtractExistentialSubtypeWitness`
    // which refers to the value bound in a `LetExpr` created
    // by `maybeOpenExistential`, but we have no guarantee that
    // the code will actually emit the logic to initialize
    // that `LetExpr`...
    //
    let strategy = inStrategy;

    var generator = strategy.makeGenerator(seed);

    let unused = generator.randomInt();
    let val = generator.randomInt();

    let modifiedVal = modifier.modify(val);

    return modifiedVal;
}

// Now we'll define a shader entry point that will use
// these interfaces to define its behavior.
//
// We'll start with the buffer for writing the test output.

//TEST_INPUT:set gOutputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param gOutputBuffer : RWStructuredBuffer<int>;

// Now we'll define a global shader parameter for the
// random number generation strategy.
//
//TEST_INPUT: globalSpecializationArg MyStrategy
//TEST_INPUT:set gStrategy = new MyStrategy{}
param gStrategy : IRandomNumberGenerationStrategy;

// The other parameter (for the modifier) will be attached
// the entry point instead, so that we are testing both
// cases.
//
[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
//TEST_INPUT: entryPointSpecializationArg MyModifier
//TEST_INPUT:set modifier = new MyModifier{}
    @Uniform modifier : IModifier,
            [SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    let tid = dispatchThreadID.x;

    let inputVal : int = tid;
    let outputVal = test(inputVal, gStrategy, modifier);

    gOutputBuffer[tid] = outputVal;
}

// Now that we've define all the logic of the entry point,
// we will define some concrete types that we can plug
// in for the interface-type parameters.


struct MyStrategy : IRandomNumberGenerationStrategy
{
    struct Generator : IRandomNumberGenerator
    {
        var state : int;

        [mutating]
        func randomInt() -> int
        {
            return state++;
        }
    }

    func makeGenerator(seed : int) -> Generator
    {
        var generator : Generator = Generator(seed);
        return generator;
    }
}

struct MyModifier : IModifier
{
    func modify(val : int) -> int
    {
        return val * 16;
    }
}
