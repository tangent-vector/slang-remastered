//TEST:REFLECTION(diag=diag):-stage compute -entry main -target spirv

[numthreads(1, 1, 1)]
void main(
    uint3 dispatchThreadID : SV_DispatchThreadID)
{
    int a = 1;
    if (a = 0) // error
    {}
    if ((a = 0)) // ok.
    {}
}
