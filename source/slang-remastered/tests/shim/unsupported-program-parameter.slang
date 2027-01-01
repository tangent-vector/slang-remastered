// The shim cannot describe the type of this program parameter to the rest of the
// compiler yet, and it reports the parameter as not supported. The CTest test
// `slangc-remastered-reports-unsupported-program-parameter`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file and expects the
// report.

struct Pair<T>
{
    var first : T;
    var second : T;
}

param pair : Pair<Int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain() {}
