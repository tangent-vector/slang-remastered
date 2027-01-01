//TEST:SIMPLE(filecheck=CHECK): -target llvm-host-ir -entry runProgram -stage dispatch

// An application that loads the code that the LLVM emitter emits finds an entry point of the
// stage `dispatch` by looking up the name of the entry point. The emitter therefore defines
// the function of such an entry point under the name of the entry point, and not under a
// mangled name. Every name that Slang mangles begins with `_S`.

// CHECK-NOT: define {{.*}} @_S
// CHECK: define {{.*}} @runProgram(
// CHECK-NOT: define {{.*}} @_S
[shader("dispatch")]
entry_point runProgram(value : int, result : out int)
{
    { result = value + 1; return; }
}
