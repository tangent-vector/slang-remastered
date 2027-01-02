// The shim cannot describe the types of these program parameters to the rest of the
// compiler yet. It reports each parameter as not supported, and names the part of the
// type that it cannot describe. The CTest test
// `slangc-remastered-reports-unsupported-program-parameter`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file and expects the
// reports in the order of the program parameters.

// A struct with generic parameters
struct Pair<T>
{
    var first : T;
    var second : T;
}

param pair : Pair<Int>;

// A struct with a field whose type leads back to the struct
struct Node
{
    var value : Int;
    var next : StructuredBuffer<Node>;
}

param node : Node;

// A type other than a core type or a struct
param tuple : (Int, Int);

// A vector whose elements are no scalars
struct Cell
{
    var value : Int;
}

param cells : Vector<Cell, 2>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain() {}
