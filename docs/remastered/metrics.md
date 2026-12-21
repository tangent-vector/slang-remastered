# Slang Remastered Metrics

Slang Remastered is a fork of the Slang compiler.
The fork has four aims toward which progress can be measured:

- A smaller compiler, with fewer targets, features, tools and public interfaces to maintain
- Diagnostics that the front end reports while it works on one module, in place of diagnostics that only the back end can report
- Code that all targets share, and that asks about the properties of the target that the compiler is generating code for, and never about the identity of that target
- A build and a test run that are fast enough to run for every change

This document defines the metrics that measure that progress, and records their values.
The metrics for the first three aims are counts of things in the source files of the repository.
The metrics for the last aim are times, which are measured on a machine.
Some metrics, such as the results of the test suite, measure progress toward no aim.
The section that defines such a metric says what the metric is recorded for.

We measure the metrics at the _fork point_, which is the commit at which the fork's `main` branch left upstream Slang, and again after each change whose purpose is to remove a part of the compiler.
A _measurement point_ is a state of the repository at which the metrics were measured.

The document has four parts:

- [The Table](#the-table) holds the value of every metric at every measurement point.
- [The Columns of the Table](#the-columns-of-the-table) says what each column is, how to add a column, and where the fork point differs from what was estimated beforehand.
- [How Each Metric Is Measured](#how-each-metric-is-measured) defines each metric precisely enough for a reader to reproduce a value, or to judge what a value means.
- [Test Results at the Fork Point](#test-results-at-the-fork-point) records the results of the test suite before the fork changes anything.

## The Table

The table has one row for each metric.
The script `extras/measure-remastered-metrics.py` measures the metrics from "Lines in `source/slang`" through "`.slang` files under `tests`" by reading the source files of a checkout.
It prints one line for each of them, which holds the value and then the name of the row, in the order of the rows.
The metrics after them need a build, and are measured by hand.
[How Each Metric Is Measured](#how-each-metric-is-measured) defines the terms that the names of the rows use.

| Metric                                                                               | Estimate at planning | Fork point         |
| ------------------------------------------------------------------------------------ | -------------------- | ------------------ |
| Lines in `source/slang`                                                              | about 518,000        | 521,314            |
| IR passes (file pairs in `source/slang/ir-passes`)                                   | 174                  | 172                |
| Pass call sites in `linkAndOptimizeIR`                                               | 204                  | 202                |
| Pass call sites in `linkAndOptimizeIR` that are target-gated                         | 100                  | 82                 |
| Target-identity references                                                           | about 1,015          | 889                |
| Diagnostic sites in pass files that only the front-end driver includes               | 34                   | 19                 |
| Pass files that only the front-end driver includes, with diagnostic sites            | 5                    | 5                  |
| Diagnostic sites in pass files that both drivers include                             | 50                   | 33                 |
| Pass files that both drivers include, with diagnostic sites                          | 8                    | 8                  |
| Diagnostic sites in pass files that only the back-end driver includes                | 249                  | 136                |
| Pass files that only the back-end driver includes, with diagnostic sites             | 38                   | 37                 |
| Diagnostic sites in pass files that neither driver includes                          | 55                   | 27                 |
| Pass files that neither driver includes, with diagnostic sites                       | 11                   | 10                 |
| Diagnostic sites in autodiff pass files that neither driver includes                 | 26                   | 12                 |
| Diagnostic sites in `source/slang/emission`                                          | 87                   | 76                 |
| Optimize-and-pray diagnostic sites, without the pass files that both drivers include | 391                  | 239                |
| Optimize-and-pray diagnostic sites, with the pass files that both drivers include    | 441                  | 272                |
| IR opcodes                                                                           | 910                  | 907                |
| AST node classes                                                                     | 724                  | 739                |
| Command-line options                                                                 | 158                  | 156                |
| Public API: COM interfaces                                                           | 27                   | 27                 |
| Public API: method names of the COM interfaces                                       | 86                   | 150                |
| Public API: method names of the reflection types                                     | 135                  | 145                |
| Public API: flat `sp*` functions                                                     | 266                  | 267                |
| Public API: flat `spReflection*` functions                                           | 169                  | 181                |
| Public API in use: method names of the COM interfaces                                | 42                   | 67                 |
| Public API in use: method names of the reflection types                              | 71                   | 75                 |
| `.slang` files under `tests`                                                         | 6,015                | 6,001              |
| Build time, in seconds                                                               | no estimate          | 148                |
| Test run time, in seconds                                                            | no estimate          | 255                |
| Tests passed                                                                         | no estimate          | 21,325             |
| Tests failed                                                                         | no estimate          | 0                  |
| Tests ignored                                                                        | no estimate          | 980                |
| Time for one compilation to load the core module, in milliseconds                    | no estimate          | not yet measurable |
| Time for `slangc` to load the built-in modules, in milliseconds (a proxy)            | no estimate          | 97                 |

A test in `extras/tests/test-measure-remastered-metrics.py` compares the names of the rows with the labels that the script prints.
The test takes the first table of this document to be this one, and takes the names from its first column, so a change to the table can make the test fail.
Whoever changes the script, or the names or the order of the rows, runs the tests of the script by running that file:

```bash
python extras/tests/test-measure-remastered-metrics.py
```

No workflow under `.github` names this file, so nothing runs these tests automatically.
A workflow that is to run them has to run the file by its path.
The name of the file has dashes, as the project's convention for file names asks, so the test discovery of `unittest` passes over the file without an error.

## The Columns of the Table

The table has a column of estimates, and then a column for each measurement point.
This list has an entry for each column:

- **Estimate at planning.**
  This column holds the estimates that the fork was planned with.
  The plan is not part of this repository.
  The estimates were made from the source of upstream Slang at release `v2026.24.2`, and a few of them from upstream commit `c653184d2c4c2ad48985e7a64fe9443497467c76`, which is three commits later.
  The planning did not record which of the estimates those few are.
  The estimates of public API use were made from slang-rhi at commit `d29c45d3f4b923c5ed4117556d59316ca1f1bb96`.
  Nothing was built or run for any of the estimates, so a metric that needs a build has no estimate.
  Several of the estimates were made with searches by regular expression, and the expressions were not recorded.
  The column is here so that a reader who meets one of these numbers in a discussion of the fork can see how it relates to a measured value.
  It is not a baseline: the baseline for every aim is the fork point.
- **Fork point.**
  The fork point is commit `b657bfa7263315a1e9da6777027cfa59f603987e`, which is upstream's release tag `v2026.24.2`.
  The metrics for public API use were measured with slang-rhi at commit `3cee449353151df9b8c914922dc1713ad69bda6b`, which is the commit that the fork point records for the `external/slang-rhi` submodule.
  The build and the tests ran on 2026-12-21, on a Windows machine with 64 logical processors, with MSVC 14.44 and the Ninja Multi-Config generator.
  The build used no compiler cache, and its configuration step downloaded the prebuilt binaries of DXC, Dawn, Tint and slang-llvm.

### Adding a Measurement Point

A change adds a column to the table when its purpose is to remove a part of the compiler: a target, a language feature, a tool, or a part of the public API.
Any other change may add a column, when its author wants the table to show what the change did to a metric; a change that moves a check into the front end is an example.
The effect of a change that adds no column appears in the next column, together with the effects of the other changes since the column before.

The author of the change adds the column in these steps:

1. Check out the submodule `external/slang-rhi` in the checkout that holds the change.
   A slang-rhi checkout in another place serves as well, when it is at the commit that the checkout records for the submodule, and when its location is passed to the script as `--slang-rhi`.
2. Run `python extras/measure-remastered-metrics.py` from the root of the checkout.
   The script measures the files as they are on disk, so it can run before the change is committed.
   For the same reason, the checkout must hold no stray file under the directories that the script searches: an untracked file there can change a count, as [Conventions That Every Count Shares](#conventions-that-every-count-shares) says.
   With `--json` the script prints the same values in a form for programs to read, in which each metric has a key that names it.
3. Add a column to the right of the table, with a heading that names the change in a few words, and copy into it the value that the script prints for each metric.
   Write each value as the other columns do, with a comma between groups of three digits.
4. When the script reports a metric as not measured, read the reason that it gives, and never write zero for the metric.
   If the reason is a fault of the checkout, such as an absent submodule, correct the fault and run the script again.
   If the change itself is the cause, do what [When a Change Alters What a Metric Rests On](#when-a-change-alters-what-a-metric-rests-on) says.
5. Check by hand three things that the script cannot check:
   - The three lists of names in this document agree with the source: the target-family predicates under [Target-Identity References](#target-identity-references), and the reporting methods and the reporting macros under [Diagnostic Sites](#diagnostic-sites).
     Those two sections describe changes to the names that the script does not report, such as a predicate that has moved to another header.
   - The two drivers that [Diagnostic Sites](#diagnostic-sites) names are still the files that run the IR passes of the front end and of the back end.
   - Each value that is lower than in the column before is lower because the change removed something that the metric counts, and not because the change wrote a declaration in a form that the script passes over.

   Bring each list up to date, and when a check finds a change that the script does not report, also do what [When a Change Alters What a Metric Rests On](#when-a-change-alters-what-a-metric-rests-on) says.

6. Measure the metrics that need a build as [Measurements That Need a Build](#measurements-that-need-a-build) describes, or write "not measured" for them.
7. Add an entry for the column to the list of columns under [The Columns of the Table](#the-columns-of-the-table).
   A commit cannot hold its own hash, so the entry gives the hash of the commit that the change is based on, and says that the values are for that commit with the change applied.
   The entry also gives whatever else a reader needs in order to repeat the measurement: the commit of slang-rhi, and the machine for the metrics that need a build.
   For each cell of the column that holds "not measured", the entry says why nobody measured the value.

In a cell of the table, "not measured" means that the metric had a value at the measurement point and that nobody measured it.
A metric that has no value yet has "not yet measurable" in its cell.

### When a Change Alters What a Metric Rests On

The definition of a metric rests on two sets of things in the source.
The first is what the script requires for the metric: a file, a directory, a declaration or a macro.
The second is wider: the names and the forms by which the script recognizes what the metric counts.
A change that alters one of those things shows in one of two ways:

- The script reports the metric as not measured, in one of the three situations that [Conventions That Every Count Shares](#conventions-that-every-count-shares) lists.
  The change has removed or renamed something that the script requires, such as `linkAndOptimizeIR` or the directory `source/slang/ast`, or it has written code that the script cannot read or that the definition does not cover, such as a `try` block in `linkAndOptimizeIR`.
- The script reports a number, and the number no longer means what the definition says.
  Step 5 of [Adding a Measurement Point](#adding-a-measurement-point) is there to find such a change.

In both cases, what the author of the change does next depends on what has become of the things that the metric counts:

- **The things are still in the code**, under another name, in another place or in another form.
  The author brings the definition in this document and the script up to date, so that the script counts them again.
  When the new definition counts something other than what the old one counted, the change also says, in the section that defines the metric, that the values before and after the change are not comparable.
  It gives the metric a new key in the script, so that a program that reads the `--json` output of several versions of the script does not compare those values, and it records the old key in the same section, so that no later metric takes it.
- **The things are gone for good**, as the diagnostic sites of the emitters would be if a change removed `source/slang/emission`.
  The author retires the metric.
  The change removes the metric from the script, and moves the row of the metric, with its values and its key, from the table to a table of retired metrics at the end of this document, which the first such change adds.
  A metric that is a sum with the retired metric as a term, as the two optimize-and-pray metrics are in this example, loses the term and keeps its key: it counts what it counted before, because the term would be zero.

A change can also remove everything that a metric counts and leave in place what the script requires for the metric.
The script then measures the metric as zero, and the author has nothing more to do.

### Where the Fork Point Differs from the Estimates

The definitions in this document were fixed without regard to the estimates.
A difference between the two columns therefore shows that the estimate was off or that it counted something else.
For the few estimates that were made from the later commit, it can also show that the source differed.
The differences that matter are these:

- **Diagnostic sites.**
  Every count of sites is between 13% and 54% lower than its estimate, while the counts of files with sites agree with the estimates to within one file.
  The agreement on files suggests that the files were classified for the estimates as they are here, and that something broader than a call that reports a diagnostic was counted as a site.
  The consequence is that the baseline for the aim of diagnostics that the front end reports is 239 [optimize-and-pray](#diagnostic-sites) sites, or 272 with the pass files that both drivers include, and not the 391 to 441 that the planning assumed.
- **Target-gated pass call sites.**
  The measured 82 is lower than the estimated 100.
  The planning did not record what made a call site target-gated.
  The definition here counts a call site only when it is nested in a statement whose gating condition names a target or a family of targets, and it leaves out the ways of depending on the target that [Pass Call Sites in `linkAndOptimizeIR`](#pass-call-sites-in-linkandoptimizeir) lists.
- **Target-identity references.**
  The measured 889 is lower than the estimated 1,015.
  The planning did not record which forms of reference were counted.
- **Method names of the COM interfaces.**
  The estimates of 86 names, with 42 in use, were for "the core interfaces", a subset that the planning did not list.
  The measured 150 names, with 67 in use, are for all 27 interfaces, so the two columns are not comparable for these two metrics.
- **Method names of the reflection types.**
  The measured 145 names, with 75 in use, are higher than the estimated 135 names, with 71 in use.
- **Flat `spReflection*` functions.**
  The headers declare 181 of these functions.
  The estimate of 169 is the number of them that the reflection types in `include/slang.h` call.
- **AST node classes.**
  The measured 739 is higher than the estimated 724.

Each of the remaining metrics that has an estimate differs from it by less than 2%.

## How Each Metric Is Measured

### Conventions That Every Count Shares

The script counts source files, and things in the text of source files.
It has no parser for the whole of C++, and reads only as much structure as a metric needs: pairs of brackets, the members of a type, and the nesting of the statements of one function.
It does not build or run anything.
These conventions hold for every metric that the script measures:

- The script reads the files that are on disk under the directories that it searches, including the files in nested directories, whether or not Git tracks them.
  A measurement should therefore be taken in a checkout with no stray files in those directories.
  At the fork point, neither a build nor a test run leaves a file that changes a count.
  The metrics for pass files are the one exception to the reading of nested directories: they require the C++ files of `source/slang/ir-passes` to stand directly in that directory, as [IR Passes](#ir-passes) says.
- A _C++ file_ is a file whose name ends in `.h` or `.cpp`.
- A _method_ of a type is a member function that the body of the type declares.
- The _code_ of a C++ file is its text without comments, string literals, character literals and preprocessor directives.
  The script looks only at code when it counts references, call sites, diagnostic sites and declarations, so a name in a comment, in a string or in the definition of a macro never counts as one of those.
  The script reads more than code in five places, and the sections for them say so.
  Three of them count or classify what they read: the count of lines, the classification of pass files by `#include` directives, and the search for calls in the clients of the public API.
  The other two read `#define` directives: one finds the names of the reporting macros, and the other checks that a file defines a macro that a metric requires, which it does for `SLANG_PASS`, `SLANG_COM_INTERFACE` and `SLANG_API`.
- The script does not expand macros.
  A use of a macro counts as the text of the use, whatever the macro expands to.
- The script does not evaluate conditional compilation.
  Code between `#if` and `#endif` counts whether or not any configuration compiles it.
  The script also relies on the brackets of that code pairing up, which fails where the branches of a conditional each open a bracket that one later bracket closes.
  We know of no such place in the files that the script reads.
- The script reports a metric as not measured, and never as a number, in three situations.
  The first is that something that the script requires for the metric is absent: a file, a directory, a declaration or a macro.
  The second is that the script cannot read a structure that the metric depends on: the text of a file, which has to be UTF-8, the pairing of its brackets, the nesting of the statements of `linkAndOptimizeIR`, or the Lua table of the IR instructions.
  The third is that the source holds something that the definition of the metric does not cover, such as a second definition of `linkAndOptimizeIR`.
  Each section below lists the cases that are particular to its metrics.
  A file that is not UTF-8, and a bracket with no partner, are cases for every metric that reads the file.
- The requirements do not catch every change that makes a count too low.
  Each definition below gives the form that a reference, a call or a declaration has to have in the source text in order to count.
  The script passes over one that has another form, and does not report it.
  Where a definition rests on a list of names that the script reads from a file, the script requires only that the file still declares one of them, so a name that moves to another file stops counting without a report.
  The sections list those names, and whoever adds a measurement point checks the lists against the source, as [Adding a Measurement Point](#adding-a-measurement-point) says.
- The script measures some metrics together, as a _group_.
  When it cannot measure one metric of a group, it reports every metric of the group as not measured.
  The metrics of one section below are one group, unless the section says otherwise.

The tests in `extras/tests/test-measure-remastered-metrics.py` check the script against the definitions of the metrics, on small examples.

### Lines in `source/slang`

The value is the number of newline characters in all the files under `source/slang`, of every type.
It is the number that `wc -l` gives for those files together:

```bash
find source/slang -type f -exec cat {} + | wc -l
```

The count is of whole files, with their comments.
The files that are not C++ count because the metric is about how much there is to maintain in the compiler's own directory, and its Slang, Lua and Markdown files are part of that.

The metric measures progress toward the aim of a smaller compiler, and a lower value is progress.
The script reports it as not measured when the directory is absent.

### IR Passes

A _pass file_ is a C++ file that stands directly in the directory `source/slang/ir-passes`.
The value is the number of names `N` for which both `N.h` and `N.cpp` are pass files.

An IR pass is conventionally one header and one implementation file whose names differ only in the suffix, so the count is close to the number of passes, and it is not exact.
Some pairs hold helpers that several passes share and no pass of their own.
A pass whose two files have names that differ in more than the suffix does not count.
At the fork point, two pass files have no partner: `slang-ir-inst-pass-base.h` is a header with no implementation file, and `slang-ir-legalize-types.cpp` is an implementation file with no header of its name.

The metric measures progress toward the aim of a smaller compiler, and a lower value is progress.

The script reports it as not measured when the directory is absent, and when a directory nested in it holds a C++ file.
Such a file is not a pass file, and a pass that a change moved there would stop counting, so the change that nests a C++ file under `ir-passes` has to extend the definitions of the metrics for pass files.
The fork point has no such file.

### Pass Call Sites in `linkAndOptimizeIR`

`linkAndOptimizeIR`, in `source/slang/slang-emit.cpp`, is the function that runs the back end's IR passes on a linked program.
A _pass call site_ is a use of the `SLANG_PASS` macro in the body of that function.
The function invokes nearly every pass through the macro.
The few passes that it calls directly do not count.

A pass call site is _target-gated_ when it is nested in a statement whose gating condition holds a [target-identity reference](#target-identity-references).
The _gating condition_ of a statement is the text that decides whether the statements nested in it run:

- For an `if`, a `for` or a `while` statement, the gating condition is the text in the parentheses after the keyword.
  An `else` branch is nested in its `if` statement, as the first branch is.
  The parentheses of a `for` statement hold more than a condition: an initialization and an increment, or a declaration and a range.
  Taking all of that text is a simplification, by which a target-identity reference in those parts also makes the call sites in the body target-gated.
- For a `switch` statement, the gating condition is the text in the parentheses together with the `case` and `default` labels of the statement.
  A `switch` over the target is therefore recognized by a label such as `case CodeGenTarget::HLSL:`.
- No other statement has a gating condition.
  The body of a `do` loop runs at least once whatever the condition of the loop is.

A call site in the parentheses of a statement is not nested in that statement.

The total of call sites measures progress toward the aim of a smaller compiler.
The target-gated call sites measure progress toward the aim of code that never asks about the identity of the target: they are the places where this function chooses its passes by that identity.
For both metrics a lower value is progress.

The script reports the two metrics as not measured in these cases:

- `source/slang/slang-emit.cpp` is absent, does not define a macro called `SLANG_PASS`, or does not hold exactly one definition of `linkAndOptimizeIR`.
- A use of `SLANG_PASS` in that file lies outside the body of `linkAndOptimizeIR`.
  The metrics count the passes of the back end only while the function invokes them itself, so a change that moves call sites into another function has to extend the definition.
- `source/slang/slang-target.h` does not meet the requirements that [Target-Identity References](#target-identity-references) lists.
- The script cannot read the nesting of a statement in the body of the function.

The script reads an expression statement or a declaration as a unit that ends at the first semicolon outside every pair of brackets.
It cannot read the nesting of such a unit in these cases:

- No semicolon ends the unit.
- The text of the unit holds, outside every pair of brackets, a keyword of another kind of statement: the `try` and `catch` of a `try` block, for example, or the `if` of a statement that follows a use of a macro that supplies its own semicolon.
- A use of `SLANG_PASS` lies inside braces within the unit, as it does in the body of a lambda.

The script also cannot read these forms of the other statements:

- A `case` or `default` label that stands outside every `switch` statement
- A label that holds a conditional operator outside every pair of brackets
- A `do` loop with no `while` after its body
- An `if`, a `switch`, a `for` or a `while` with no parenthesis after the keyword

The script looks only at the statements that a call site is nested in, so the metric for target-gated call sites leaves out other ways in which a call site can depend on the target.
They include these:

- The call site comes after a `return` that the function takes only for some targets.
- A gating condition tests a variable that was computed from the target earlier in the function, such as `emitSpirvDirectly`.
- A gating condition asks about the target in a form that is not a target-identity reference, such as a capability of the target or `ArtifactDescUtil::isCpuLikeTarget`.
- An operator of an expression decides whether the call site runs, as `&&` does in `isMetalTarget(target) && SLANG_PASS(pass)`.
- The call site is in the parentheses of a loop, in a part that runs only after the condition of the loop has held, as the last part of the parentheses of a `for` statement does.

### Target-Identity References

We want code that all targets share to ask about the properties of the target that the compiler is generating code for, and never about the identity of that target.
A _target-identity reference_ is a place where code names a target, or asks whether the target belongs to a family of targets, in one of two forms:

- A reference to an enumerator of `CodeGenTarget`, written as `CodeGenTarget::` and a name.
  The enumerators `Unknown`, `None` and `CountOf` name no target, and references to them do not count.
- A call to a target-family predicate.
  The name of a predicate in its own declaration, or at the head of its own definition, is not a call.
  The script recognizes a call by the name of the predicate and an opening parenthesis after it, and takes the name for a declaration or for the head of a definition when `bool` stands directly before it.
  A function of the same name in another class or namespace therefore counts as well.

Not every reference of the first form asks about the identity of the target.
A statement such as `return CodeGenTarget::HLSL;` names a target and tests nothing.
The script cannot tell such a reference from a test, so it counts both.

A _target-family predicate_ is a function that `source/slang/slang-target.h` declares with the result type `bool`, a name that begins with `is`, and a first parameter of the type `CodeGenTarget` or `TargetRequest*`.
A call to a function of this form asks whether the target is a certain target or belongs to a family of targets, as a call to `isKhronosTarget` does.
What a call asks is what the name of the function says, however the function computes its answer: `isCPUTarget` counts although its definition asks about the artifact description of the target.
The functions of the header that ask about a property of the target have names that begin with other words, as `doesTargetSupportClassInstances` and `areResourceTypesBindlessOnTarget` do, and calls to them do not count.

The form describes how the header names its functions at the fork point.
The header states no such rule, so a later change can add a function that the form sorts wrongly: a function of this form that asks about a property, or a function of another form that asks about a family of targets.
The script cannot notice that, and the metric then counts the wrong calls.
Whoever adds a measurement point therefore checks the functions of the header against the list below, as step 5 of [Adding a Measurement Point](#adding-a-measurement-point) says, and brings this definition up to date when the form no longer sorts them rightly.

The script reads the names of the predicates from the header.
At the latest measurement point they are these:

- `isCPUTarget`
- `isCPUTargetViaLLVM`
- `isCUDATarget`
- `isD3DTarget`
- `isHLSLBasedTarget`
- `isHeterogeneousTarget`
- `isKernelTarget`
- `isKhronosTarget`
- `isMetalTarget`
- `isSPIRV`
- `isWGPUTarget`

The value is the number of target-identity references in the code of the C++ files under `source/slang`.
The references in the body of a function count wherever the function is, so the definition of a predicate, and the definition of a function that answers a question about a property by naming targets, each add their references to the value.
Moving a test of a family behind a function that is named for a property therefore lowers the value only by gathering the references into the definition of that function.

The metric measures progress toward the aim of code that never asks about the identity of the target, and a lower value is progress.
The aim is for the code outside the files that implement a single target to hold no test of the identity of the target.
At the fork point no file is set apart as implementing a single target, so the value covers every C++ file under `source/slang`.
The change that sets such files apart brings this definition up to date, so that the value covers the other files alone.
Even then the value will not reach zero, because of the references that test nothing, and nobody has counted those.

The script reports the metric as not measured in these cases:

- `source/slang/slang-target.h` is absent, or does not define `CodeGenTarget` as an `enum class`.
- `CodeGenTarget` lacks one of the three enumerators that name no target.
  If one of them had a new name, each reference to it would count as a reference to a target.
- The header declares no target-family predicate.
  The script cannot tell a header whose predicates are gone from one whose predicates have moved to another file, where calls to them would not count, so the change that removes the last predicate has to change the definition here as well.
  The script does not notice when only some of the predicates move to another file.
  The check in step 5 of [Adding a Measurement Point](#adding-a-measurement-point) is what finds that.

Code can ask about the identity of the target in other forms, which do not count:

- A test of a capability of the target, such as `CapabilityAtom::hlsl`
- A test of the `SourceLanguage` that an emitter produces
- A test of the artifact description of the target, such as `ArtifactDescUtil::isCpuLikeTarget`
- A call to a function that asks about a family of targets and that a file other than `slang-target.h` declares
- A use of one of the `SLANG_*` constants of the public `SlangCompileTarget` enumeration
- A case for a target in the Slang code of the core module, such as a `case` of a `__target_switch`

### Diagnostic Sites

A _diagnostic site_ is a place where code reports a diagnostic to a `DiagnosticSink`, in one of two forms:

- A call to a reporting method, written with `->` or with `.`
- A use of a reporting macro

The _reporting methods_ are the methods `diagnose`, `diagnoseRaw` and `diagnoseWithoutSourceView` of `DiagnosticSink`.
At the latest measurement point, they are the public methods of the class to which a caller passes the diagnostic to report.
The class has one more public method that reports a diagnostic, `noteInternalErrorLoc`.
It adds to an internal error of the compiler a note that says where the error arose, and a call to it is not a diagnostic site.
The script recognizes a call of the first form by the name of the method alone.
It cannot tell the type of the object that the method is called on, so a call to a method of one of these names in another class counts as well.

A _reporting macro_ is a function-like macro that `source/slang/slang-diagnostics.h` defines, and whose definition holds a call of the first form.
The script reads the names of the reporting macros from the `#define` directives of that header.
At the latest measurement point they are `SLANG_DIAGNOSE_UNEXPECTED`, `SLANG_INTERNAL_ERROR` and `SLANG_UNIMPLEMENTED`, and each of them reports a failure of the compiler.

A function that reports a diagnostic on behalf of its callers is one site, however many places call it.

We want the compiler to report every diagnostic about a user's program while the front end works on one module, before it writes the compiled module out.
A diagnostic that the compiler can report only later, once the back end has linked and specialized a whole program, is what we call an _optimize-and-pray_ diagnostic.
The name describes the position of the user: a module that the front end accepted can still be rejected when the back end optimizes a program that uses it, so the user can only compile each combination of modules and options and hope.
The metrics for diagnostic sites estimate how many sites report diagnostics of each of these two kinds.

The script cannot tell from text when a pass runs, so we define the metrics by a proxy.
The front end runs IR passes on each module by itself, and the back end runs IR passes on a linked program.
One file drives each of these two sequences of passes, and includes the headers of the passes that it runs:

- The _front-end driver_ is `source/slang/lower-to-ir/slang-lower-to-ir.cpp`.
- The _back-end driver_ is `source/slang/slang-emit.cpp`, which holds `linkAndOptimizeIR`.

The pass files are the ones that [IR Passes](#ir-passes) defines.
The _header of a pass file_ is the header among the pass files whose name differs from the name of the file at most in the suffix: `N.h` for both `N.h` and `N.cpp`.
A pass file falls into one of four categories, by which drivers include its header:

| Category of the pass file                         | The front-end driver includes its header | The back-end driver includes its header |
| ------------------------------------------------- | ---------------------------------------- | --------------------------------------- |
| Pass file that only the front-end driver includes | Yes                                      | No                                      |
| Pass file that both drivers include               | Yes                                      | Yes                                     |
| Pass file that only the back-end driver includes  | No                                       | Yes                                     |
| Pass file that neither driver includes            | No                                       | No                                      |

A driver includes the header `N.h` when it has an `#include` directive, outside any comment, with a quoted path that ends in `ir-passes/N.h`.
An implementation file with no header of its name, such as `slang-ir-legalize-types.cpp`, is a pass file that neither driver includes.

For each of the four categories, [the table of metrics](#the-table) has two metrics:

- The number of diagnostic sites in the pass files of the category
- The number of pass files of the category that hold at least one diagnostic site

The other metrics for diagnostic sites are these:

- "Diagnostic sites in autodiff pass files that neither driver includes" is the number of diagnostic sites in the pass files of that category whose names contain `autodiff`.
  The metric is for this category alone because the estimates at planning gave the number for it alone.
  Automatic differentiation has sites in other pass files as well, and those count in the categories of their files.
- "Diagnostic sites in `source/slang/emission`" is the number of diagnostic sites in the C++ files under that directory.
  The emitters run only in the back end, so their files are not classified.
- "Optimize-and-pray diagnostic sites, without the pass files that both drivers include" is the sum of three of the metrics above: the sites in pass files that only the back-end driver includes, the sites in pass files that neither driver includes, and the sites in `source/slang/emission`.
- "Optimize-and-pray diagnostic sites, with the pass files that both drivers include" adds the sites in pass files that both drivers include to that sum.

The two optimize-and-pray metrics measure progress toward the aim of diagnostics that the front end reports, and a lower value is progress.
The same holds for the four metrics that are the terms of those sums.
The other metrics for diagnostic sites measure progress toward no aim:

- A higher value of the metric for the sites in pass files that only the front-end driver includes is not a step back: a check that moves into the front end takes its diagnostic sites with it.
- The four metrics for the number of pass files with sites show over how many files the sites of a category are spread.
- The metric for the autodiff pass files shows how much of the metric for pass files that neither driver includes would go with automatic differentiation, which is a feature that can be removed as a whole.

The two optimize-and-pray metrics are an estimate, for these reasons:

- A pass in a file that both drivers include runs in the front end and in the back end, and only a reading of each of its sites can tell which of them the back end alone can reach.
  The two metrics give the total without any of those sites and with all of them.
- The pass files that neither driver includes are counted with the back end, on the expectation that code of the back end is their main user.
  Nobody has checked that file by file.
  Such a file can hold helpers that several passes share, a pass that another pass file runs, or code that an emitter includes.
- A driver can include the header of a pass for a declaration that it needs, without running the pass.
- A use of a reporting macro reports a failure of the compiler, and not a fault in the user's program, although some uses do reject a program that the back end cannot compile.
  The metrics count every use.
  At the fork point, 30 of the 76 sites in `source/slang/emission` are uses of a reporting macro, and no site in a pass file is.
- Code that runs after linking also lives outside `ir-passes` and `emission`, for example in `source/slang/slang-emit.cpp` itself and in `source/slang/ir`.
  The diagnostic sites in those files do not count in any metric.

The script measures these metrics in three groups: the metrics for the pass files, the metric for `source/slang/emission`, and the two optimize-and-pray metrics, which need both of the other groups.
It reports the metrics of a group as not measured in these cases:

- `source/compiler-core/slang-diagnostic-sink.h` is absent, does not define the class `DiagnosticSink`, or defines the class without one of the three reporting methods.
  The script does not notice a new method that reports a diagnostic.
- `source/slang/slang-diagnostics.h` is absent, or defines no reporting macro.
  The script does not notice when only some of the reporting macros move to another file.
- A driver or a directory that the group reads is absent.
  The group for `source/slang/emission` reads no driver.
- A directory nested in `source/slang/ir-passes` holds a C++ file, for the groups that read the pass files.

### IR Opcodes

`source/slang/ir/slang-ir-insts.lua` defines the instructions of the IR as a tree, in a Lua table called `insts`.
An entry of the tree that has entries nested in it is a category of instructions.
An entry that has none is an instruction with an opcode of its own.
The value is the number of entries of the second kind.

The value equals the number of `kIROp_` enumerators that the build generates from the table, without the enumerators that mark the first and the last opcode of a category.

The metric measures progress toward the aim of a smaller compiler, and a lower value is progress.

The script reports the metric as not measured when the file is absent, when it has no table called `insts`, when the table holds Lua that is not a table constructor, a name, a string, a number or a comment, or when an entry of the tree is not of the form `{ name = { ... } }`.

### AST Node Classes

The value is the number of names of classes that are defined in the headers under `source/slang/ast` and that are `NodeBase` or derive from it.
A class derives from `NodeBase` when the chain that starts at the class, and goes from each class to the first base class that its definition names, reaches `NodeBase`.
The count includes the abstract classes.

The script recognizes a definition by its form: the keyword `class` or `struct`, the name, an optional `final`, an optional list of base classes, and the opening brace of the body.
It has three limits:

- It knows a class by its name alone, without the scope that the class is defined in.
- It follows only the first base class of a definition.
- It passes over a definition that has a macro between the keyword and the name.

At the fork point none of the limits changes the value.
A search of these headers finds one definition for every class that counts, with one base class, and no definition with such a macro.

The metric measures progress toward the aim of a smaller compiler, and a lower value is progress.

The script reports the metric as not measured when the directory is absent, and when no header in it defines `NodeBase`.

### Command-Line Options

`source/slang/slang-options.cpp` describes the command-line options in arrays of `Option` records, one array for each category of the help text.
The value is the number of records in those arrays.

The script recognizes an array by a definition of the form `const Option name[] = { ... }`, with or without a size in the brackets, and a record by a pair of braces directly inside the braces of the array.
One record is one option, however many spellings the record gives it: `-h`, `-help` and `--help` are one option.
The value of an option, such as the name of a target, is not an option.

The metric measures progress toward the aim of a smaller compiler, and a lower value is progress.

The script reports the metric as not measured when the file is absent, when it holds no array of `Option` records, and when the braces of an array hold anything other than records in braces of their own, with commas between them.

### Public API

The metrics for the public API measure three layers of it, which are defined as follows:

- A _COM interface_ is a `struct` or a `class` that `include/slang.h` defines with a use of the `SLANG_COM_INTERFACE` macro among its members.
  The macro gives the type its GUID.
  The deprecated `ICompileRequest` interface is defined in `include/slang-deprecated.h`, so it does not count, and neither do the interfaces of `include/slang-gfx.h`.
- A _flat `sp*` function_ is a function that a header in `include` declares with the `SLANG_API` macro, and whose name is `sp` followed by an upper-case letter and the rest of the name.
  The script recognizes a declaration of the form `SLANG_API`, a result type, and the name, with no parenthesis between the macro and the name.
  The `spReflection*` functions are the flat `sp*` functions whose names begin with `spReflection`, so the metric for them counts a part of what the metric for flat `sp*` functions counts.
  At the fork point `include/slang-deprecated.h` declares all of the flat `sp*` functions but one, `spGetBuildTagString`, which `include/slang.h` declares.
- A _reflection type_ is a `struct` or a `class` that `include/slang.h` defines, that is not a COM interface, and whose body mentions a function whose name begins with `spReflection`.
  The reflection types hold no data, and their methods forward to the `spReflection*` functions.

The three layers are the ones that the estimates at planning cover, and they are not the whole of the API.
The headers also declare enumerations and types that carry data, and at the fork point `include/slang.h` exports 21 functions whose names begin with `slang_`, such as `slang_createGlobalSession2`.
No metric counts any of those.

At the fork point there are 11 reflection types:

- `Attribute`
- `DeclReflection`
- `EntryPointReflection`
- `FunctionReflection`
- `GenericReflection`
- `ShaderReflection`
- `TypeLayoutReflection`
- `TypeParameterReflection`
- `TypeReflection`
- `VariableLayoutReflection`
- `VariableReflection`

The COM interfaces and the reflection types are measured in method names.
The _method names_ of a set of types are the distinct names of the methods of those types.
A name counts once when several types of the set declare it, and once when a type overloads it.
The name is the unit, and not the method, because the metrics for use of the API can only look for calls by name.
A constructor, a destructor and an operator have no name of their own, and do not count.

The script recognizes a declaration of a method by its form: at least one token, such as the result type, then the name, a parameter list, an optional `const`, and then a body, a semicolon, or the `= 0` of a pure virtual function.
It passes over a method that is declared in another form, such as one whose parameter list is followed by `override`, by `noexcept` or by a trailing result type.
It also passes over a type whose definition has a macro between the keyword `struct` or `class` and the name.
At the fork point, the COM interfaces and the reflection types declare every method in the form that the script recognizes.
In the bodies of those types, the only declarations with a parameter list that the script does not take for a method are uses of `SLANG_COM_INTERFACE`.
No definition of a type in `include/slang.h` has such a macro.

The five metrics measure progress toward the aim of a smaller compiler, and a lower value is progress.

The script reports the five metrics as not measured when the directory `include` or the file `include/slang.h` is absent, when `include/slang.h` lacks a definition of either of the macros `SLANG_COM_INTERFACE` and `SLANG_API`, or when it defines no reflection type.

### Public API in Use

We mean to remove from the public API whatever its clients do not use.
The _clients_ are the three bodies of code whose use of the API the plan for the fork chose to keep working:

- slang-rhi, whose code is in `src` in the slang-rhi source tree, which is the submodule `external/slang-rhi`
- The render test tool, in `tools/render-test`
- The examples, in `examples`

Other code in the repository also calls the API, such as `slangc`.
That code is not a client, and it does not decide what the API keeps: when a part of the API goes, the code that calls it changes or goes with it.

A method name is _in use_ when a C++ file of a client calls a method of that name, of whatever type: when the file holds `->` or `.`, the name, and an opening parenthesis, outside comments, string literals and character literals.
The search reads the preprocessor directives of a file as well as its code, because a client can make a call in the definition of a macro.

The two metrics measure progress toward no aim by themselves.
The difference between a metric for method names and its metric for names in use is what we can remove, and removing it serves the aim of a smaller compiler.

A value can be wrong in both directions:

- It is usually too high.
  Matching by name cannot tell a call to `slang::TypeReflection::getName` from a call to a `getName` that a client defines for itself, and it is least reliable for common names, such as `release`, `write` and `getName`.
- It can be too low.
  The search misses a call that is not written as a call to a method through `->` or `.`, and a call in a file of a client that is not a C++ file.
  A client also uses a method without calling it when the client implements an interface for the compiler to call, as slang-rhi implements `ISlangBlob`.

Before a change removes a method from the API because of these metrics, its author should therefore search the clients for the name of the method.

The values depend on the commit of slang-rhi, which the entry for each measurement point records.
The script reports the two metrics as not measured when it does not find the slang-rhi source tree or one of the other two directories, and when it cannot measure the metrics of [Public API](#public-api).

### `.slang` Files under `tests`

The value is the number of files under `tests` whose names end in `.slang`.

The value is not the number of tests.
One `.slang` file can hold several tests, and some hold none, such as a module that a test imports.
The test runner also finds tests in files of other types under `tests`, such as `.hlsl` and `.glsl` files, which this metric does not count.
The metrics "Tests passed", "Tests failed" and "Tests ignored" count tests as the test runner does.

The metric records how large the part of the test suite that is written in Slang is, and neither direction is progress in itself.
The script reports it as not measured when the directory is absent.

### Measurements That Need a Build

The script does not make these measurements.
Each of them depends on the machine, so the entry for a measurement point says which machine it used, and values from different machines cannot be compared.

**Build time.**
The value is the wall-clock time, in seconds, to configure with the `default` preset and then build every target with the `release` preset, starting from an empty build directory and without a compiler cache:

```bash
cmake --preset default
cmake --build --preset release
```

The configuration step downloads prebuilt binaries that the build depends on, so its part of the time depends on the network as well.
At the fork point, the configuration step took about 59 of the 148 seconds.
The metric measures progress toward the aim of a fast build, and a lower value is progress.

**Test run time and test results.**
The values come from one run of the whole test suite with a Release build, from the root of the checkout:

```bash
build/Release/bin/slang-test -use-test-server -server-count 16
```

The time is the wall-clock time of the command, in seconds.
The numbers of tests passed, failed and ignored are the ones in the summary that the test runner prints at the end.
The test runner reports a test as _ignored_ when it does not run the test, because the file of the test disables it or because the test needs a tool or a graphics API that the machine does not provide.
The number of tests that run therefore depends on the machine as well as on the commit.

The time measures progress toward the aim of a fast test run, and a lower value is progress.
The number of tests failed has to stay at zero.
The numbers of tests passed and ignored record how much the run covers, and they fall when a change removes the tests of a feature together with the feature.

**Time for one compilation to load the core module.**
At the fork point, a process loads the core module once, and every compilation in the process shares the loaded objects.
We plan to end that sharing, so that compilations are independent of one another: each compilation of a module will own every object that it creates or loads.
Each compilation will then have to load what it needs of the core module from the module's serialized form, and this metric is for the time that the loading takes, in milliseconds.
The metric has no value at the fork point, because no compilation loads the core module for itself, so its cell in the table says "not yet measurable".
The change that ends the sharing decides which compilations to time, and adds that to this definition.

Every compilation will pay this cost once the sharing ends, and a test run is made of many compilations.
The metric therefore measures progress toward the aim of a fast test run, and a lower value is progress.

Until the change that ends the sharing lands, the table records a proxy: the time that a `slangc` process spends loading its built-in modules.
`slangc` reports the time when it compiles with the option `-report-perf-benchmark`, on the line for `loadBuiltinModule`.
The value in the table is the median of that time, in milliseconds, over 21 runs of this command with a Release build, where `trivial.slang` holds one empty compute shader:

```bash
build/Release/bin/slangc -report-perf-benchmark trivial.slang -target spirv -o trivial.spv
```

```slang
[shader("compute")]
[numthreads(1, 1, 1)]
void computeMain() {}
```

At the fork point the 21 times ranged from 95 to 104 milliseconds.

The proxy differs from the metric in two ways:

- `slangc` loads two built-in modules, the core module and the GLSL module, and the time covers both.
- The compiler reads the declarations of a serialized module on demand, so the time covers what an empty shader needs and not the whole of either module.

## Test Results at the Fork Point

A change to the fork is judged against the tests that passed before it, so this section records the state of the tests at the fork point.

The whole test suite ran once at the fork point, as [Measurements That Need a Build](#measurements-that-need-a-build) describes, on the machine that the entry for the fork point names.
The machine provided Vulkan, Direct3D 11, Direct3D 12, CUDA, WebGPU, and the CPU and LLVM targets.
It did not provide the Metal compiler.

The results were these:

- 21,325 tests passed.
- No test failed.
- 980 tests were ignored.

No test that ran at the fork point failed.
When one of those tests fails after a change, in a run on the same machine, the failure is therefore a regression, unless the change removed what the test covers.
On another machine, a test can also fail for a reason that no change caused, such as a different driver for the graphics hardware.
The 980 ignored tests have no result at the fork point, so this record says nothing about a failure of one of them on a machine that can run it.

This section records how many tests ran and how many were ignored, and not which ones.
To learn whether a test that fails after a change ran and passed at the fork point, a maintainer runs that test in a checkout of the fork point, on the machine of the failing run.

One test failed on its first attempt and passed when the test runner retried it:

- `tests/language-feature/defer/complex-block.slang (llvm)`

On the first attempt the test's program printed nothing where three lines of output were expected.
A failure of this test that does not repeat is not evidence against a change.
