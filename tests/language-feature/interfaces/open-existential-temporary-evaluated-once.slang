// The checker declares a temporary for an interface-typed value whose members are used, such as
// the result of `getMaker()` in `getMaker().make(1)`. The type of a variable that is initialized
// with such a call refers to that temporary when the member returns an associated type. Each
// temporary is evaluated exactly once, also when the type of the variable depends on it.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type

interface IHandle
{
    func getId() -> int;
}

struct File : IHandle
{
    var id : int;
    func getId() -> int { return id; }
}

interface IMaker
{
    associatedtype Product : IHandle;
    func make(id : int) -> Product;
    func find(id : int) -> Optional<Product>;
    func shared() -> Ref<Product>;
}

// The file that `FileMaker.shared` refers to.
@Strand var gSharedFile : File;

struct FileMaker : IMaker
{
    typealias Product = File;

    func make(id : int) -> File
    {
        var file : File;
        file.id = id;
        return file;
    }

    func find(id : int) -> Optional<File>
    {
        if (id < 0)
            return none;
        return make(id);
    }

    func shared() -> Ref<File> { return gSharedFile; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// The first element of the buffer counts the calls of `getMaker`.
func getMaker() -> IMaker
{
    outputBuffer[0]++;
    var maker : FileMaker;
    return maker;
}

// Store the number of `getMaker` calls so far, followed by the last digit `id`.
func record(index : int, id : int)
{
    outputBuffer[index] = outputBuffer[0] * 10 + id;
}

func getIdOf<T : IHandle>(handle : T) -> int
{
    return handle.getId();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // BUF: 9

    // BUF-NEXT: 11
    let a = getMaker().make(1);
    record(1, a.getId());

    // BUF-NEXT: 22
    var b = getMaker().make(2);
    record(2, b.getId());

    // BUF-NEXT: 33
    if (let c = getMaker().find(3))
        record(3, c.getId());

    // BUF-NEXT: 44
    for (let d = getMaker().make(4); outputBuffer[4] == 0;)
        record(4, d.getId());

    // The variable is used after another temporary has been evaluated.
    // BUF-NEXT: 65
    let e = getMaker().make(5);
    let f = getMaker().make(6);
    record(5, getIdOf(e));

    // The argument has a temporary of its own.
    // BUF-NEXT: 87
    let g = getMaker().make(getMaker().make(1).getId() + 6);
    record(6, g.getId());

    // The member returns a reference, which the initial value of the variable opens.
    // BUF-NEXT: 98
    gSharedFile.id = 8;
    let h = getMaker().shared();
    record(7, h.getId());
}
