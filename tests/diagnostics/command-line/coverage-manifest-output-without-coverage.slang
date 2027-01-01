// coverage-manifest-output-without-coverage.slang
// Regression test that verifies E45108 fires when the manifest path is set without coverage.
//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -stage compute -entry main -coverage-manifest-output sidecar.json

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
}

//CHECK: error[E45108]
//CHECK-SAME: requires a coverage tracing option
