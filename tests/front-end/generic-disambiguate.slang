//TEST:SIMPLE(filecheck=CHECK): -target spirv
import "generic-disambiguate-module";

// CHECK: OpEntryPoint

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var x : Foo<Foo<Foo<Foo<float>>>>; //   error 20002: syntax error.
}