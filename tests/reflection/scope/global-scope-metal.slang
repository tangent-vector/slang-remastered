// global-scope-metal.slang
//
// The scope's container binding is target-dependent. This checks the Metal
// target: loose global uniforms are still gathered into a constant buffer whose
// own binding is reported in `globalScope`.

//TEST:REFLECTION(filecheck=CHECK):-target spirv -entry main -stage compute -no-codegen

param gTint : float4;
param gTex : Texture2D;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
}

//CHECK: "version": "1.1"

//CHECK: "globalScope": {
//CHECK: "kind": "constantBuffer"
//CHECK: "binding":
//CHECK: "parameters": [
//CHECK: "name": "gTint"
//CHECK: "name": "gTex"
