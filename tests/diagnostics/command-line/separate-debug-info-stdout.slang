// separate-debug-info-stdout.slang

//TEST:SIMPLE(diag=CHECK1):-target spirv -g2 -separate-debug-info -entry main -stage compute
//CHECK1: 00109

//TEST:SIMPLE(diag=CHECK2):-target spirv -g2 -separate-debug-info -entry main -stage compute -o -
//CHECK2: 00109

//TEST:SIMPLE(diag=CHECK3):-target spirv -g2 -separate-debug-info -whole-program
//CHECK3: 00109

//TEST:SIMPLE(diag=CHECK4):-target spirv -g2 -separate-debug-info -whole-program -o -
//CHECK4: 00109

//CHECK5: 00109

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
}
