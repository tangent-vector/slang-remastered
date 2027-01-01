// Tests inlined function call-stack reconstruction via DebugInlinedAt; -O1 performs the inlining.
//TEST:SPVDB_DEBUGGER(filecheck=SPVDB): -entry main -stage compute -O1

func add_values(x : uint, y : uint) -> uint { return x + y; }

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(@Uniform inputA : RWStructuredBuffer<uint>,
          @Uniform inputB : RWStructuredBuffer<uint>,
          @Uniform output : RWStructuredBuffer<uint>)
{
    var a : uint = inputA[0];
    var b : uint = inputB[0];
    output[0] = add_values(a, b);
}

// SPVDB-CMD: descriptor 0 0 [7]
// SPVDB-CMD: descriptor 0 1 [5]
// SPVDB-CMD: descriptor 0 2 [0]
// SPVDB-CMD: break inlined.slang 4
// SPVDB-CMD: run
// SPVDB-CMD: location
// SPVDB-CMD: backtrace
// SPVDB-CMD: locals
// SPVDB-CMD: run
// SPVDB-CMD: read 0 2

// SPVDB: stopped: Breakpoint
// SPVDB: location: {{.*}}inlined.slang:4
// SPVDB: frame[0]: add_values at {{.*}}inlined.slang:4
// SPVDB: frame[1]: main at {{.*}}inlined.slang:{{[0-9]+}}
// SPVDB: local: x = 7
// SPVDB: local: y = 5
// SPVDB: stopped: EntryFinished
// SPVDB: read[0][2]: [12]
