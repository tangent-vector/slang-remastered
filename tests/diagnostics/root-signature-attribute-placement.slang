// Checks the placement restriction of the [RootSignature] attribute:
// it is only valid on functions, not on other declarations.

//TEST:SIMPLE(diag=CHECK):-stage compute -entry main -target spirv

[RootSignature("x")]
/*CHECK:
 ^^^^^^^^^^^^^ invalid attribute placement
 ^^^^^^^^^^^^^ attribute 'RootSignature' is not valid here
*/
struct S {}
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main() {}
