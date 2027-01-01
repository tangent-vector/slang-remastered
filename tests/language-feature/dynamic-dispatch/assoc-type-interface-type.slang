// Associated type constrained to conform to an interface creates nested
// dynamic dispatch: first dispatch resolves the IProcessor method, then
// the returned Handler (which conforms to IHandler) requires a second dispatch.
// Issue #9884
//
// Uses createDynamicObject with type_conformance to ensure runtime dispatch
// is not specialized away by the compiler.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IHandler
{
    func handle(x : int) -> int;
}

struct DoubleHandler : IHandler
{
    func handle(x : int) -> int { return x * 2; }
}

struct TripleHandler : IHandler
{
    func handle(x : int) -> int { return x * 3; }
}

interface IProcessor
{
    associatedtype Handler : IHandler;
    func getHandler() -> Handler;
}

struct ProcessorA : IProcessor
{
    typealias Handler = DoubleHandler;
    var pad : float;  // Data field for createDynamicObject AnyValue packing
    func getHandler() -> DoubleHandler { return DoubleHandler(); }
}

struct ProcessorB : IProcessor
{
    typealias Handler = TripleHandler;
    var pad : float;  // Data field for createDynamicObject AnyValue packing
    func getHandler() -> TripleHandler { return TripleHandler(); }
}

//TEST_INPUT: type_conformance ProcessorA:IProcessor = 0
//TEST_INPUT: type_conformance ProcessorB:IProcessor = 1

func createProcessor(id : uint, data : float) -> IProcessor
{
    return createDynamicObject<IProcessor>(id, data);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Test 1: ProcessorA -> DoubleHandler -> handle(5) = 10
    let procA = createProcessor(0, 1.0);
    let hA = procA.getHandler();
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    outputBuffer[0] = hA.handle(5);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    // CHECK: 10

    // Test 2: ProcessorB -> TripleHandler -> handle(5) = 15
    let procB = createProcessor(1, 2.0);
    let hB = procB.getHandler();
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    outputBuffer[1] = hB.handle(5);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    // CHECK: 15

    // Test 3: Using associated type annotation (proc.Handler)
    let proc2 = createProcessor(0, 3.0);
    var h2 : proc2.Handler = proc2.getHandler();
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    outputBuffer[2] = h2.handle(3);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    // CHECK: 6

    // Test 4: Associated type annotation with ProcessorB
    let proc3 = createProcessor(1, 4.0);
    var h3 : proc3.Handler = proc3.getHandler();
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    outputBuffer[3] = h3.handle(4);
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
    // CHECK: 12
}
