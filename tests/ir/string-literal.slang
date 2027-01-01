//TEST:SIMPLE(filecheck=CHECK):-dump-ir -stage compute -entry main

// CHECK: global_hashed_string_literals("Hello \t\n\0x083 World")
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(
    [SystemValue("DispatchThreadID")] tid : uint)
{
	"Hello \t\n\0x083 World";
}

