// global-scope-none.slang
//
// When the global scope has no loose uniform parameters (only resources, which
// bind directly), no constant buffer is introduced, so the scope is unwrapped:
// `kind: "none"`, with the resources listed as parameters.

//TEST:REFLECTION(filecheck=CHECK):-target spirv -profile sm_5_0 -no-codegen

param gTex : Texture2D;
param gSamp : SamplerState;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
}

//CHECK: "version": "1.1"

//CHECK: "globalScope": {
//CHECK: "kind": "none"
//CHECK: "parameters": [
//CHECK: "name": "gTex"
//CHECK: "name": "gSamp"
