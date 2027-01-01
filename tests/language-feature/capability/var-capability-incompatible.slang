//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv
[require(hlsl)]
struct MyType
{}

//CHECK: error[E36107]
[shader("compute")]
[numthreads(1,1,1)]
entry_point f1()
{
    var t : MyType;  // compile to spirv should result error here.
}

param t2 : ConstantBuffer<MyType>;
//CHECK: error[E36107]
[shader("compute")]
[numthreads(1,1,1)]
entry_point f2()  // compile to spirv should result error here.
{
    var t3 : ConstantBuffer<MyType> = t2;
}
