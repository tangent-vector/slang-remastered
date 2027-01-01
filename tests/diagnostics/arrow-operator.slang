//TEST:SIMPLE(diag=diag): -target spirv

struct Type
{
    var member : int;
}

struct CB
{
    var ptr : Type*;
}
param cb : ConstantBuffer<CB>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var val : Type;

    val->member = 2; // Error.
//diag:^^ cannot dereference type
//diag:^^ cannot dereference type 'Type', do you mean to use '.'?

    // OK.
    let a = cb->ptr->member;

}
