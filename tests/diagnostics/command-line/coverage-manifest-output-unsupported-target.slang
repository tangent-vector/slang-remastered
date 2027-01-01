// coverage-manifest-output-unsupported-target.slang
// Regression test that verifies E45112 fires when the selected target emits no coverage metadata.
//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -stage compute -entry main -trace-coverage -coverage-manifest-output sidecar.json

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
}

//CHECK: error[E45112]
//CHECK-SAME: did not produce coverage metadata
