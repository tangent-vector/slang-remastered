# The Examples at the Fork Point

This document describes the directories under `examples/` as they stood when Slang Remastered began, and it proposes what should happen to them.

Slang Remastered is an experimental fork of [Slang](https://github.com/shader-slang/slang), and it began from Slang's release `v2026.24.2`.
The plan for the fork schedules the removal of features, compilation targets, tools, and parts of the public API from the repository, and the replacement of the compiler's front end with a new one that accepts a new language.
Some examples lose what they demonstrate, or what they are built on, to one of those removals.
The other examples have to go on working while the repository changes around them.

The document does the following:

- It gives each directory a disposition: a proposal to delete the directory, a proposal to keep it, a proposal to keep it on a condition, or, for two examples, a statement that the maintainer has to choose.
  For each directory that it proposes to delete, it names the removal that is the reason.
- It says which of the other examples, and which directories of shared code, the change that makes each removal has to edit, and how.
- It lists the files outside those directories that depend on a directory, and that a change that deletes the directory therefore has to change.
- It records how each example that it does not propose to delete ran at release `v2026.24.2`.
- It records what the host code of each such example assumes about its shader code, what the shader code uses that the new language leaves out, and which parts of the public API the host code calls.

The section [Terms](#terms) fixes the meaning of the words that this introduction uses for the fork and for the parts of an example, such as "the plan", "the maintainer", "host code", and "shader code".

The document covers Windows and Linux, and it says nothing about other platforms.
Those two are the platforms that the plan names as candidates for the one configuration that the fork's continuous integration builds and tests.
The plan does not choose between them, and nothing in it provides for building or testing the fork on a third platform.
Where an edit that the document describes touches code for an Apple platform, the document says so and leaves that code to the author of the change.

The document records the state of release `v2026.24.2`, and it was written in December 2026, when the fork began.
Nobody keeps it current, and the history of the repository shows which removals have been made.
A later change may correct an error in the document.
When the maintainer decides something about a directory differently from this document, or settles something that the document leaves open, the change that acts on the decision adds a dated note at the end of the section [The Disposition of Each Directory](#the-disposition-of-each-directory), and it leaves the rest of the document as it is.
A note overrides what the rest of the document says about the directory.

## Terms

The following terms have a fixed meaning in this document.

The first group of terms concerns the fork:

- _Upstream_ is the Slang project, whose repository is `shader-slang/slang`.
- The _fork point_ is upstream's release `v2026.24.2`, from which the fork began.
- The _maintainer_ is the person who decides the fork's scope and design.
- The _plan_ is the fork's work plan.
  The maintainer keeps the plan outside this repository, so this document restates what it takes from the plan.
  It restates the edition of the plan that is dated 20 December 2026.
- The _legacy front end_ is the front end that the fork inherited from upstream.
  The plan schedules a _new front end_ to replace it, and the _new language_ is the language that the new front end accepts.
- A _cut_ is a removal, or a group of related removals, that the table under [The Cuts](#the-cuts) lists as one row.
  The plan schedules each cut, and each cut makes it necessary, or may make it necessary, to delete or to edit a directory under `examples/`.
  One cut, the cut of coverage instrumentation, is _conditional_: the plan schedules it only for the case that coverage instrumentation blocks another change, which may never happen.

The second group concerns the examples:

- An _example_ is a directory under `examples/` that holds a demonstration of its own, and not only code for other directories to use.
  `platform-test` counts as an example, although it exists to test a library and has no shader code.
- The _shader code_ of an example is its `.slang` files.
- The _host code_ of an example is its C++ or JavaScript code.
  In most examples, the host code compiles the shader code and runs it.
- A _shader program_ is a set of modules and entry points that host code composes through the compilation API, in order to generate code for it or to reflect on it.
- A _helper directory_ is a directory under `examples/` that holds code that examples share.
  A helper directory is not an example.
- A _port_ of an example is a change that rewrites the example's shader code in the new language, and that changes the host code wherever the rewriting requires it.

The third group concerns the _disposition_ of a directory, which is what this document says about the future of the directory:

- A directory is _marked for deletion_ when the document proposes that a change that makes a cut delete it, and the cut is not the conditional cut.
- A directory is _marked to keep_ when the document proposes that it remain.
- A directory is _marked to keep on a condition_ when the document proposes that it remain unless the conditional cut is made.
- A directory is _undecided_ when the document makes no proposal and leaves the choice to the maintainer.

The first three dispositions are proposals, and the fourth is a statement that the choice is the maintainer's.

Thirteen examples are not marked for deletion, and the table under [The Disposition of Each Directory](#the-disposition-of-each-directory) identifies them.
Much of this document concerns those thirteen.
It refers to them as the examples that are not marked for deletion, and not as the examples that remain, because five of them can still be deleted: the two undecided examples, and the three that are marked to keep on a condition.
The _conditionally kept coverage examples_ are those three: `shader-coverage-backends`, `shader-coverage-bvh-traversal`, and `shader-coverage-image-pipeline`.

The fourth group concerns running an example:

- A _rendering API_ is one of the following graphics interfaces:
  - Vulkan
  - Direct3D 11
  - Direct3D 12
  - Metal
  - WebGPU
- _slang-rhi_ is the library in `external/slang-rhi` through which most examples use a rendering API.
- A _device type_ is a value of slang-rhi's enumeration `DeviceType`, with which host code says what kind of device slang-rhi is to create.
  The enumeration has one value for each rendering API, one for running shader code on the CPU, one for running it through CUDA, and `DeviceType::Default`, which this document calls the _default device type_.
  When host code asks for the default device type on Windows, slang-rhi tries to create a Direct3D 12 device, and it tries Vulkan only when it cannot create one.
  On Linux, slang-rhi creates a Vulkan device.
- A _path_ of `shader-coverage-backends` is everything in that example that only one value of its option `--backend` uses.
  The four paths are named after the four values, `cpu`, `cuda`, `vulkan`, and `metal`.
  The largest part of each path is one function in `main.cpp`, which is `runCpu`, `runCuda`, `runVulkan`, or `runMetal`.
- An example runs in _test mode_ when its host code recognizes the option `--test-mode`, or its other spelling `-test-mode`, and its command line contains the option.
  [Test Mode](#test-mode) says what test mode changes.

## Where the Dispositions Come From

The plan gives one criterion for the examples.
It says to maintain the examples that build with Vulkan and that use only features that the fork retains, and to delete the examples that depend on a feature that the plan schedules for removal.

We read the first condition as excluding an example that cannot be built or run without a rendering API other than Vulkan.
An example that uses no rendering API meets the condition as we read it, and two of the examples that are marked to keep are of that kind: `cpu-shader-llvm` runs its shader code on the CPU, and `reflection-api` runs no shader code.
The first condition by itself excludes `wgpu-html5` and `wgpu-slang-wasm`, which render with WebGPU, and a cut also removes what each of them is built on.
It is also the condition that is open for `gpu-printing`, which the runs at the fork point did not show to work on Vulkan.

The dispositions in this document are our application of that criterion to the code of each example.
The maintainer has not reviewed them one by one, so each disposition other than "undecided" is a proposal.
The author of a change that makes a cut acts on the proposals as this document states them, unless a dated note at the end of [The Disposition of Each Directory](#the-disposition-of-each-directory), or the maintainer's direction for that change, says otherwise.
Only the two undecided examples need a decision before a change, and the subsection for each of them says which change that is.

For most examples the criterion gives a plain answer.
Applying it took judgment in the following cases:

- In a part that is separate from the rest of it, an example can use something that a cut removes.
  We do not mark such an example for deletion, and the change that makes the cut edits it.
  Every example that the table under [The Cuts](#the-cuts) names in the column **Edits** is such a case.
  `reflection-api` and `shader-coverage-backends` lose the most to their edits, and the subsection that covers each of them under [The Examples Not Marked for Deletion](#the-examples-not-marked-for-deletion) gives our reason for not marking it for deletion.
- An example can demonstrate something that survives the cuts through host code or shader code that is written throughout against something that does not, so that keeping the example means writing that code again.
  We mark such an example for deletion when another example already demonstrates what the rewriting would preserve, as for `cpu-hello-world` and `ray-tracing`, or when no rewriting can preserve what the example demonstrates, as for `shader-coverage-tutorial`.
  The list under [The Examples Marked for Deletion](#the-examples-marked-for-deletion) gives the reason for each of the three.
  When the rewriting would preserve something that no other example demonstrates, the example is undecided, and `model-viewer` is the one such case.
- `nv-aftermath-example` demonstrates the capture of a GPU crash dump, which survives the cuts, together with obfuscation, which does not.
  An edit could remove the second and leave the first, as in the first case.
  We mark the example for deletion all the same, because the build includes it only when it finds a software development kit that the repository does not hold, so nobody could build or check the edited example without that kit.
  The list under [The Examples Marked for Deletion](#the-examples-marked-for-deletion) gives the reason in full.
- `gpu-printing` is undecided for another reason: the plan does not say whether the cut of classes, strings, and COM reaches what the example uses.

The subsection for each undecided example under [The Examples Not Marked for Deletion](#the-examples-not-marked-for-deletion) says what the maintainer has to decide.

A helper directory takes its disposition from the examples that use it.
It is marked to keep when an example that is marked to keep, or an undecided example, uses it, and marked to keep on a condition when only conditionally kept coverage examples use it.
No helper directory is used only by examples that are marked for deletion.

## The Disposition of Each Directory

At the fork point, `examples/` holds 29 directories: 24 examples and 5 helper directories.
The following table gives the disposition of each directory, in alphabetical order.

| Directory                        | Kind    | Disposition         |
| -------------------------------- | ------- | ------------------- |
| `autodiff-texture`               | Example | Delete              |
| `cpu-com-example`                | Example | Delete              |
| `cpu-hello-world`                | Example | Delete              |
| `cpu-shader-llvm`                | Example | Keep                |
| `example-base`                   | Helper  | Keep                |
| `example-main`                   | Helper  | Keep                |
| `example-winmain`                | Helper  | Keep                |
| `gpu-printing`                   | Example | Undecided           |
| `hello-world`                    | Example | Keep                |
| `mlp-training`                   | Example | Delete              |
| `mlp-training-coopvec`           | Example | Delete              |
| `model-viewer`                   | Example | Undecided           |
| `nv-aftermath-example`           | Example | Delete              |
| `platform-test`                  | Example | Keep                |
| `ray-tracing`                    | Example | Delete              |
| `ray-tracing-pipeline`           | Example | Keep                |
| `reflection-api`                 | Example | Keep                |
| `reflection-parameter-blocks`    | Example | Keep                |
| `shader-coverage-backends`       | Example | Keep on a condition |
| `shader-coverage-bvh-traversal`  | Example | Keep on a condition |
| `shader-coverage-common`         | Helper  | Keep on a condition |
| `shader-coverage-image-pipeline` | Example | Keep on a condition |
| `shader-coverage-tutorial`       | Example | Delete              |
| `shader-object`                  | Example | Delete              |
| `shader-toy`                     | Example | Keep                |
| `stacktrace-windows`             | Helper  | Keep                |
| `triangle`                       | Example | Keep                |
| `wgpu-html5`                     | Example | Delete              |
| `wgpu-slang-wasm`                | Example | Delete              |

In the table, "Delete" stands for "marked for deletion", "Keep" for "marked to keep", and "Keep on a condition" for "marked to keep on a condition".

Of the 24 examples, 11 are marked for deletion and 13 are not.
Of those 13, 8 are marked to keep, 3 are marked to keep on a condition, and 2 are undecided.

The dated notes that the introduction describes follow this paragraph.
Each note records a decision of the maintainer that differs from the table, or that settles an undecided example, and it overrides what the rest of the document says about the directory.

## The Cuts

The following table lists the cuts.
We made the table by reading the code of every example against the removals that the plan schedules.

The rows follow the order in which the plan lists those removals, with two exceptions.
The cut of the backends of slang-rhi stands after the cut of the emitters and downstream compilers, although the plan decides it with the fork's build configuration and not in its list of removals.
The conditional cut stands last.
The order of the rows is not an order in which the cuts have to be made.
As far as we can tell, the plan fixes no order among these cuts, and the remarks after the table state the one constraint on their order that the examples impose.

The table has the following columns:

- **Cut** gives the name by which the rest of the document refers to the cut, as in "the cut of the capability system".
- **What the cut removes** describes the cut as far as it matters to the examples.
- **Deletes** names the directories that a change that makes the cut deletes.
- **Edits** names the examples and the helper directories that a change that makes the cut has to edit, or may have to edit.
  The subsection that covers each example under [The Examples Not Marked for Deletion](#the-examples-not-marked-for-deletion) describes its edits, and the edits to a helper directory follow the table under [The Helper Directories](#the-helper-directories).
- **Undecided** names each undecided example whose future the cut bears on.
  What a change that makes the cut does to such an example depends on a decision of the maintainer, or on a run of the example, and the subsection for the example says how.

| Cut                                              | What the cut removes                                                                                                                                                                                                                                                                                                                                                                                                                                                      | Deletes                                                                                                                                    | Edits                                                                                         | Undecided      |
| ------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------- | -------------- |
| Compile requests, obfuscation, and record/replay | `slang::ICompileRequest`, and the functions of the older compilation API that `include/slang-deprecated.h` declares, such as `spCreateSession`, `spCreateCompileRequest`, and `spCompile`. Obfuscation. Record/replay.                                                                                                                                                                                                                                                    | `cpu-com-example`, `nv-aftermath-example`                                                                                                  | None                                                                                          | None           |
| Emitters and downstream compilers                | Every emitter except the SPIR-V emitter and the LLVM emitter. Every target that needs a removed emitter, or that needs a downstream compiler other than `slang-llvm`; those targets include DXIL, WGSL, Metal, CUDA, and C++. The route to SPIR-V through GLSL. `prelude/`. The downstream-compiler wrappers, except what `slang-llvm` and the validation of SPIR-V need. Every family of layout rules except two, which the plan calls the two in use and does not name. | `cpu-com-example`, `cpu-hello-world`, `shader-coverage-tutorial`, `wgpu-html5`, `wgpu-slang-wasm`                                          | `cpu-shader-llvm`, `reflection-api`, the conditionally kept coverage examples, `example-base` | None           |
| Backends of slang-rhi                            | Every backend of slang-rhi except the Vulkan backend. The fork's build turns the other backends off through slang-rhi's CMake options.                                                                                                                                                                                                                                                                                                                                    | None                                                                                                                                       | `example-base`                                                                                | `gpu-printing` |
| Autodiff                                         | Automatic differentiation                                                                                                                                                                                                                                                                                                                                                                                                                                                 | `autodiff-texture`, `mlp-training`, `mlp-training-coopvec`                                                                                 | None                                                                                          | None           |
| Values of interface type                         | Values and shader parameters whose type is an interface, whether or not the type is written with the keyword `dyn`, and with them the specialization of a shader program to the concrete types that host code binds to such parameters                                                                                                                                                                                                                                    | `shader-object`                                                                                                                            | None                                                                                          | `model-viewer` |
| Classes, strings, and COM                        | `class` declarations, strings, COM interfaces, and the attributes `[DllImport]` and `[DllExport]`                                                                                                                                                                                                                                                                                                                                                                         | `cpu-com-example`                                                                                                                          | None                                                                                          | `gpu-printing` |
| Link-time specialization                         | `extern` and `export` declarations                                                                                                                                                                                                                                                                                                                                                                                                                                        | `cpu-com-example`                                                                                                                          | None                                                                                          | None           |
| `RayQuery` and `HitObject`                       | The `RayQuery` and `HitObject` types                                                                                                                                                                                                                                                                                                                                                                                                                                      | `ray-tracing`                                                                                                                              | None                                                                                          | None           |
| Cooperative vectors and matrices                 | The cooperative vector and cooperative matrix types                                                                                                                                                                                                                                                                                                                                                                                                                       | `mlp-training-coopvec`                                                                                                                     | None                                                                                          | None           |
| Capability system                                | Capability declarations, the `[require(...)]` attribute, and the checking of capabilities                                                                                                                                                                                                                                                                                                                                                                                 | None                                                                                                                                       | `hello-world`, `reflection-api`, the conditionally kept coverage examples                     | None           |
| Matrix layout modes                              | Every matrix layout mode except row-major                                                                                                                                                                                                                                                                                                                                                                                                                                 | None                                                                                                                                       | `reflection-api`                                                                              | None           |
| `tools/gfx`                                      | The `tools/gfx` library and `include/slang-gfx.h`                                                                                                                                                                                                                                                                                                                                                                                                                         | None                                                                                                                                       | `reflection-parameter-blocks`                                                                 | None           |
| WebAssembly build                                | `source/slang-wasm` and its build configuration                                                                                                                                                                                                                                                                                                                                                                                                                           | `wgpu-slang-wasm`                                                                                                                          | None                                                                                          | None           |
| Coverage instrumentation, which is conditional   | The compiler pass that adds counters to shader code, and the API that reports where the counters are and what they count                                                                                                                                                                                                                                                                                                                                                  | The conditionally kept coverage examples, `shader-coverage-common`, and `shader-coverage-tutorial` if an earlier change has not deleted it | None                                                                                          | None           |

A change that makes a cut also deletes each directory that the table names for the cut in the column **Deletes**.
When the table names a directory for several cuts, the first change that makes one of them deletes the directory.
A deleted example remains in the history of the repository, so a later change that brings a removed feature back can restore the example from the fork point.

The following remarks qualify the table.

**A cut can be made by more than one change.**
The plan's procedure is one change for each removal that it lists, and a row of the table can stand for several of those removals.
The row for the emitters and downstream compilers, for instance, stands for the removal of the emitters, which the plan lists as one removal, and for the removals of the route to SPIR-V through GLSL, of the downstream-compiler wrappers and `prelude/`, and of families of layout rules.
Where this document speaks of "the change that makes the cut", it means the change that removes the particular thing on which the directory in question depends.
The list under [The Examples Marked for Deletion](#the-examples-marked-for-deletion) names that thing for each example that is marked for deletion, and the description of each edit names it for the edit.

**The table leaves out two removals that the plan schedules.**
The first is a reduction of `include/slang.h` to what the following three clients call:

- The library slang-rhi
- The tool that runs the fork's GPU tests, which at the fork point is `tools/render-test`
- The examples that the fork still has when the reduction is made

By that definition, the reduction removes nothing that an example calls at that time, so it requires no edit to an example.
[What the Examples Call in the Public API](#what-the-examples-call-in-the-public-api) records what the examples that are not marked for deletion called at the fork point, for the author of the reduction.
The second removal is the deletion of the legacy front end.
It reaches every example that has shader code, so no row of the table could name the directories that it affects, and [The Port to the New Language](#the-port-to-the-new-language) covers it.

**`include/slang-deprecated.h` holds declarations that the cut of compile requests, obfuscation, and record/replay has to leave.**
`include/slang.h` includes that header.
The header declares the following, among other things:

- The functions of the older compilation API, which create and use a session or a compile request, such as `spCreateSession`, `spCreateCompileRequest`, and `spCompile`
- About 180 functions whose names begin with `spReflection`, which the inline reflection methods in `include/slang.h` call
- `spComputeStringHash`, which the host code of `gpu-printing` calls

The plan describes what the cut removes from the header as `ICompileRequest` and the functions for compiling, and it does not list the functions.
We take the cut to remove the functions of the first kind, which is why the table names `cpu-com-example`, whose host code calls `spCreateSession`, beside this cut.
The functions of the second kind have to stay declared in a header that `include/slang.h` includes, whatever the change does with the rest of `include/slang-deprecated.h`.
So does `spComputeStringHash`, for as long as the fork has `gpu-printing`.

**A change that removes an enumerator that the host code of `reflection-api` names also edits `reflection-api`.**
The host code of `reflection-api` names enumerators of nine public enumerations, which its subsection lists.
The table names `reflection-api` only beside the cuts that require another edit as well.

**The edits assume that a change removes a declaration from a public header outright.**
`CLAUDE.md` still carries upstream's rules for the public headers, which require binary and source compatibility for callers, and which forbid removing a method or an enumerator.
The plan schedules removals from the public headers, and it says that the fork does not promise compatibility with upstream's public API, so the edits in this document follow the plan and not those rules.
Revising `CLAUDE.md` is outside this document.

**The cut of the backends of slang-rhi has to be made no later than the cut of the emitters and downstream compilers.**
The plan decides that the fork builds slang-rhi with every backend except Vulkan turned off, and it does not say when.
On Windows, slang-rhi tries Direct3D 12 first when host code asks for the default device type.
slang-rhi's Direct3D 12 backend asks the compiler for DXIL, which the cut of the emitters and downstream compilers removes.
With that cut made and the Direct3D 12 backend still present, an example that asks for the default device type on Windows would get a Direct3D 12 device, for which its shader code would no longer compile.
Once slang-rhi has only its Vulkan backend, an example that asks for the default device type on Windows gets a Vulkan device, as it already does on Linux.

**The cut of coverage instrumentation is conditional.**
The plan says that the fork retains coverage instrumentation until the first time that coverage instrumentation blocks another change, and that the author of that change then removes coverage instrumentation instead of adapting it to the change.
The plan does not define the condition more closely, and such a change may never come.

**For an undecided example, a cut can lead to a deletion, to an edit, or to nothing.**
The change that makes the cut of values of interface type either rewrites `model-viewer` or deletes it.
The change that makes the cut of classes, strings, and COM either deletes `gpu-printing` or leaves it as it is.
After the cut of the backends of slang-rhi, a run of `gpu-printing` shows whether the example needs a repair.
The subsections for the two examples explain the alternatives.

## Files That Depend on an Example or a Helper Directory

A change that deletes an example, or a helper directory, also has to change the files that depend on the directory.
The following table lists the files that the deletion would otherwise leave broken, and the files that would go on pointing a reader at a directory that no longer exists.
The table has one row for each file.
To find the files that depend on one directory, an author reads the last column of every row, because three rows describe their directories as a group and do not name each one.

We made the table in three steps:

- We read the two files that lie directly in `examples/`.
- We searched the repository for the name of each directory, outside `examples/` and outside `external/`, which holds third-party code.
- We searched the files of each directory that is not marked for deletion for the names of the examples that are marked for deletion, and we found no reference to one.
  We made the same search for the names of the undecided examples and of the conditionally kept coverage examples.
  The only references that it found are among the conditionally kept coverage examples and `shader-coverage-common`, which the change that makes the conditional cut deletes together.

A file that depends on a directory without naming it can therefore be missing from the table.
The table has two such files, `tools/CMakeLists.txt` and `tests/expected-failure-nogpu.txt`, only because another row led to each of them.

| File                                                                                                                                 | How the file depends on the directories                                                                                                                                                          | Directories that the file names                                                                                                                                                                          |
| ------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `examples/CMakeLists.txt`                                                                                                            | It calls `add_subdirectory` for each example that has a build target, and it defines the build targets of four helper directories.                                                               | Every example except `shader-coverage-tutorial`, `wgpu-html5`, and `wgpu-slang-wasm`, and every helper directory except `shader-coverage-common`                                                         |
| `examples/README.md`                                                                                                                 | It introduces the examples to a reader, and one of its tables says what each of the four examples of coverage demonstrates.                                                                      | `gpu-printing`, `hello-world`, `shader-object`, and the four examples whose names begin with `shader-coverage-`                                                                                          |
| `.github/workflows/ci-examples.sh`                                                                                                   | It lists the examples that upstream's continuous integration runs.                                                                                                                               | `cpu-com-example`, `cpu-hello-world`, `gpu-printing`, `hello-world`, `model-viewer`, `platform-test`, `ray-tracing`, `ray-tracing-pipeline`, `reflection-api`, `shader-object`, `shader-toy`, `triangle` |
| `tests/expected-example-failure-github.txt`                                                                                          | It lists the examples that `ci-examples.sh` skips on each platform.                                                                                                                              | `gpu-printing`, `hello-world`, `model-viewer`, `platform-test`, `ray-tracing`, `ray-tracing-pipeline`, `shader-object`, `shader-toy`, `triangle`                                                         |
| `tools/slang-unit-test/unit-test-replay-record.cpp`                                                                                  | It has one unit test of record/replay for each example that it names. At the fork point, the macro `SLANG_IGNORE_TEST` at the start of the function `runTest` disables every one of these tests. | `autodiff-texture`, `cpu-hello-world`, `gpu-printing`, `model-viewer`, `ray-tracing`, `ray-tracing-pipeline`, `shader-object`, `triangle`                                                                |
| `tests/expected-failure-nogpu.txt`                                                                                                   | It lists five of the unit tests in the previous row by the names of the tests, such as `replayRecord_autodiff_texture`.                                                                          | None by name. The five tests are those for `autodiff-texture`, `gpu-printing`, `ray-tracing`, `ray-tracing-pipeline`, and `triangle`.                                                                    |
| `tools/slang-unit-test/unit-test-coverage-counters.cpp`                                                                              | It includes `shader-coverage-common/coverage-counters.h`.                                                                                                                                        | `shader-coverage-common`                                                                                                                                                                                 |
| `tools/CMakeLists.txt`                                                                                                               | It puts `examples/` on the include path of the unit tests, which is what lets the include in the previous row resolve.                                                                           | None by name                                                                                                                                                                                             |
| `tools/vk-pipeline-create/main.cpp`                                                                                                  | It includes `examples/hello-world/vulkan-api.h`.                                                                                                                                                 | `hello-world`                                                                                                                                                                                            |
| `tools/slang-unit-test/unit-test-coverage-cuda-runtime.cpp`                                                                          | A comment refers to the example.                                                                                                                                                                 | `shader-coverage-backends`                                                                                                                                                                               |
| Three files in `tools/gfx-unit-test/`: `compute-smoke.slang`, `mutable-shader-object.slang`, and `shader-cache-specialization.slang` | A comment in each says that the file is a copy of the example's shader code.                                                                                                                     | `shader-object`                                                                                                                                                                                          |
| `source/slang/slang-reflection-json.cpp`                                                                                             | A comment refers to a function in `examples/reflection-api/main.cpp`.                                                                                                                            | `reflection-api`                                                                                                                                                                                         |

Documents under `docs/`, and one under `tools/`, also name examples.
This document does not ask a change to edit them.
Each of them describes a feature or a tool of upstream Slang at length, and where a cut removes the feature, the whole document goes out of date, and not only its reference to an example.
The plan has no rule for revising or deleting upstream's documentation, so this document leaves those documents alone.
The following table lists them so that the author of a change knows that the references exist.

| Document                                                                          | Examples that the document names                            |
| --------------------------------------------------------------------------------- | ----------------------------------------------------------- |
| `docs/cpu-target.md`                                                              | `cpu-com-example`, `cpu-hello-world`                        |
| `docs/user-guide/01-get-started.md`                                               | `hello-world`                                               |
| `docs/user-guide/07-autodiff.md`                                                  | `autodiff-texture`                                          |
| `docs/user-guide/09-reflection.md`                                                | `reflection-api`                                            |
| `docs/user-guide/a3-01-shader-coverage.md`                                        | The four examples whose names begin with `shader-coverage-` |
| `docs/design/shader-coverage.md`, `docs/design/shader-coverage-host-interface.md` | The conditionally kept coverage examples                    |
| `tools/shader-coverage/README.md`                                                 | The conditionally kept coverage examples                    |

## The Examples Marked for Deletion

The following list says what each example that is marked for deletion demonstrates, and why we marked it for deletion under the criterion in [Where the Dispositions Come From](#where-the-dispositions-come-from).
The table under [The Cuts](#the-cuts) says which change deletes it.
The items are in alphabetical order.

- **`autodiff-texture`** propagates derivatives backward into a texture.
  The cut of autodiff removes what the example demonstrates.
- **`cpu-com-example`** calls between host code and shader code through a COM interface.
  The cut of classes, strings, and COM removes what the example demonstrates: its shader code declares a COM interface and uses the type `NativeString`.
  The example also uses `export` declarations, compiles through the C++ emitter, and calls `spCreateSession`, which is one of the functions of the older compilation API that `include/slang-deprecated.h` declares.
- **`cpu-hello-world`** runs a compute shader on the CPU.
  The cut of the emitters and downstream compilers removes the C++ emitter and `prelude/`.
  The host code calls the compiled shader code through the types and the calling convention that `prelude/slang-cpp-types.h` defines, so keeping the example would mean writing its host code again.
  The LLVM emitter also compiles a compute shader for the CPU, and `cpu-shader-llvm` already demonstrates that.
- **`mlp-training`** trains a neural network with automatic differentiation.
  The cut of autodiff removes what the example demonstrates.
- **`mlp-training-coopvec`** trains a neural network with automatic differentiation and cooperative vectors.
  The cuts of autodiff and of cooperative vectors and matrices remove what the example demonstrates.
- **`nv-aftermath-example`** captures a GPU crash dump with the Nsight Aftermath SDK, from obfuscated shader code whose source maps allow debugging at the source level.
  The cut of compile requests, obfuscation, and record/replay removes obfuscation, which is one of the two things that the example demonstrates.
  It also removes `slang::ICompileRequest`, through which the host code turns obfuscation on.
  The capture of a crash dump would survive an edit that removes the code for obfuscation and for the source maps that go with it.
  We mark the example for deletion all the same, because the build includes it only when the build option `SLANG_ENABLE_AFTERMATH` is set and the build finds an installed Aftermath SDK, which the repository does not hold.
  Nobody could build or check the edited example without that SDK, and the build that [The Machine and the Build](#the-machine-and-the-build) describes did not include the example.
- **`ray-tracing`** traces rays from a compute shader.
  The cut of `RayQuery` and `HitObject` removes `RayQuery`, with which the shader code traces every ray.
  Tracing the rays in another way would mean writing the shader code and the host code again, and `ray-tracing-pipeline` already traces the same scene with a ray-tracing pipeline.
- **`shader-coverage-tutorial`** measures coverage with `slangc`, for a compute shader that runs on the CPU.
  The cut of the emitters and downstream compilers removes the target `shader-sharedlib`, for which the compiler generates code through the C++ emitter and a C++ compiler.
  The host code calls the compiled shader code with the calling convention and the parameter layout of that target.
  The compiler does not instrument code that it generates for the CPU through the LLVM emitter, so the example has no other CPU target to move to.
  The directory has no build target, and scripts in it run `slangc`.
- **`shader-object`** specializes a compute shader to the concrete type that the host code binds to a shader parameter of interface type.
  The cut of values of interface type removes what the example demonstrates.
- **`wgpu-html5`** renders in a web browser with WebGPU, from shader code that `slangc` compiles to WGSL.
  The cut of the emitters and downstream compilers removes the WGSL emitter, on whose output the example runs.
  The directory has no build target, and a script in it runs `slangc`.
- **`wgpu-slang-wasm`** compiles shader code to WGSL in a web browser, and renders with WebGPU.
  The cut of the emitters and downstream compilers removes the WGSL emitter, and the cut of the WebAssembly build removes the build of the compiler that runs in a web browser.
  The example demonstrates nothing without those two.

## How the Examples Ran at the Fork Point

We ran every example that is not marked for deletion from a Release build of the fork point.
This section records how we ran them and what each run produced, as evidence of what worked at the fork point.

### The Machine and the Build

The runs used the following machine and build:

- Windows 11, with an NVIDIA RTX A6000 and driver 595.71, which reports Vulkan 1.4.329
- A Release build of the fork point, made with MSVC through the `default` CMake preset

That build includes slang-rhi with the following six backends:

- Direct3D 11
- Direct3D 12
- Vulkan
- CPU
- CUDA
- WebGPU

The build puts the executables of the examples, and `slang.dll`, in `build/Release/bin/`.
The one exception is the executable of `shader-coverage-backends`, which the build puts in `build/examples/shader-coverage-backends/Release/`.
We ran that executable with `build/Release/bin/` on the `PATH`, so that it could load `slang.dll`.

### Test Mode

An example that opens a window runs until someone closes the window.
The runs were unattended, so we ran each such example in test mode, in which it exits by itself.

The helper directory `example-base` implements test mode.
`TestBase::parseOption` recognizes the option `--test-mode` and records it.
For an example that opens a window, `WindowedAppBase::initializeBase` and the function template `innerMain` then make a run in test mode differ from an ordinary run in the following ways:

- The run creates no window and no swap chain.
- The run renders one frame to a texture and then exits.
- The run creates its slang-rhi device with validation turned off, through `DeviceDesc::enableValidation`.
- The run compiles its shader code without debug information.

A run in test mode therefore does not exercise presenting a frame to a window, and it does not report what slang-rhi's validation would report.

In test mode, the host code of an example can also call `TestBase::printEntrypointHashes`.
That function prints one hash for each pair of an entry point and a target.
`IComponentType::getEntryPointHash` computes each hash from everything that the entry point depends on and from the settings of the target.

The following table says what the option `--test-mode` does to each example that is not marked for deletion.

| Examples                                                                          | What the option `--test-mode` does                                                                                                                                                                                                                           |
| --------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `model-viewer`, `platform-test`, `ray-tracing-pipeline`, `shader-toy`, `triangle` | The example opens a window in an ordinary run, and the option causes the four differences above. `platform-test` has no shader code, so the last of the four does not apply to it. `model-viewer`, `ray-tracing-pipeline`, and `triangle` also print hashes. |
| `gpu-printing`, `hello-world`                                                     | The example never opens a window, and the option only makes it print hashes.                                                                                                                                                                                 |
| `cpu-shader-llvm`, `reflection-api`, `reflection-parameter-blocks`                | The example never opens a window, and the option has no effect.                                                                                                                                                                                              |
| The conditionally kept coverage examples                                          | The example never opens a window. Its host code does not call `TestBase::parseOption`, and it rejects the option, as it rejects every option that it does not know, with exit code 1.                                                                        |

### Where Each Example Runs Its Shader Code

The following table says how the host code of each example that is not marked for deletion chooses what its shader code runs on.
`platform-test` has no shader code, and for it the table says how the host code chooses the device that it creates.

| Examples                                                                                         | How the host code chooses                                                                                                                                              |
| ------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `model-viewer`, `platform-test`, `ray-tracing-pipeline`, `shader-toy`, `triangle`                | It asks slang-rhi for the device type that the option `-api` names, and `-api vulkan` names Vulkan. Without the option, it asks slang-rhi for the default device type. |
| `gpu-printing`                                                                                   | It always asks slang-rhi for the default device type, and no option changes the choice.                                                                                |
| `reflection-parameter-blocks`, `shader-coverage-bvh-traversal`, `shader-coverage-image-pipeline` | It always asks slang-rhi for the Vulkan device type.                                                                                                                   |
| `hello-world`                                                                                    | It always calls Vulkan directly.                                                                                                                                       |
| `shader-coverage-backends`                                                                       | Its option `--backend`, which is required, chooses one of its four paths. The `vulkan` path calls Vulkan directly.                                                     |
| `cpu-shader-llvm`                                                                                | It runs the shader code on the CPU, and it uses no rendering API.                                                                                                      |
| `reflection-api`                                                                                 | It runs no shader code.                                                                                                                                                |

[Terms](#terms) says what slang-rhi creates for the default device type.
Because `gpu-printing` accepts only the default device type, the build that we ran could not run it on Vulkan.

### How an Example Finds Its Shader Code

Most examples find their shader code through `ExampleResources::resolveResource` in `example-base`.
That function looks for a file at `examples/<directory>/<file>`, relative to the current directory, then relative to the parent of the current directory, and then relative to the parent of that.
When it finds the file in none of those places, it returns the name of the file alone, so that the example looks in the current directory.
Several examples also write files into the current directory.
We ran each example from a scratch directory that held a copy of `examples/`, so that the function found the shader code at the first of those places, and so that the files that the examples wrote stayed out of the repository.
The commands in the table under [Results](#results) assume such a directory.

The conditionally kept coverage examples do not use that function.
The option `--demo-dir` names the directory that holds their shader code.
Without the option, such an example looks in the directory that held its host code when the example was built, and then, if the shader code is no longer there, in the current directory.

### Results

Every run in the following table exited with code 0.
The rows are in alphabetical order.

| Example                          | Command                                                                                                                   | What the shader code ran on                                   | What the run printed or wrote                                                                                                                                         |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `cpu-shader-llvm`                | `cpu-shader-llvm-jit`, and then `cpu-shader-llvm-link`                                                                    | The CPU                                                       | Each executable wrote the image `cpu-shader-llvm.png`, of 96,349 bytes                                                                                                |
| `gpu-printing`                   | `gpu-printing`                                                                                                            | The device that slang-rhi created for the default device type | The line `[GraphicsLayer]: INFO: IRHI::createDevice: Debug layer is enabled.`, then 32 lines from `println` and 32 lines from `printf_`                               |
| `hello-world`                    | `hello-world`                                                                                                             | Vulkan                                                        | 16 sums, which are the even numbers from `0.000000` to `30.000000`                                                                                                    |
| `model-viewer`                   | `model-viewer -api vulkan --test-mode`                                                                                    | Vulkan                                                        | 2 hashes                                                                                                                                                              |
| `platform-test`                  | `platform-test -api vulkan --test-mode`                                                                                   | Nothing; it created a Vulkan device                           | `No window available for event setup.`                                                                                                                                |
| `ray-tracing-pipeline`           | `ray-tracing-pipeline -api vulkan --test-mode`                                                                            | Vulkan                                                        | 6 hashes                                                                                                                                                              |
| `reflection-api`                 | `reflection-api`                                                                                                          | Nothing                                                       | 2,420 lines, which hold the layouts of both shader programs, each for DXIL and for SPIR-V                                                                             |
| `reflection-parameter-blocks`    | `reflection-parameter-blocks`                                                                                             | Vulkan                                                        | Nothing                                                                                                                                                               |
| `shader-coverage-backends`       | `shader-coverage-backends --backend=vulkan --demo-dir=examples/shader-coverage-backends`                                  | Vulkan                                                        | The hit counts of 8 lines, of which line 16 has 0 hits and line 26 has 1, and the files `vulkan.coverage-manifest.json` and `vulkan.counters.bin`                     |
| `shader-coverage-bvh-traversal`  | `shader-coverage-bvh-traversal --mode=smoke --demo-dir=examples/shader-coverage-bvh-traversal --output-dir=<directory>`   | Vulkan                                                        | A summary of 96 of 130 lines, 8 of 12 functions, and 38 of 61 branches covered, and the files `smoke.coverage-manifest.json` and `smoke.counters.bin`                 |
| `shader-coverage-image-pipeline` | `shader-coverage-image-pipeline --mode=smoke --demo-dir=examples/shader-coverage-image-pipeline --output-dir=<directory>` | Vulkan                                                        | A summary of 56 of 123 lines, 11 of 17 functions, and 14 of 48 branches covered, and the files `smoke.coverage-manifest.json`, `smoke.lcov`, and `smoke.counters.bin` |
| `shader-toy`                     | `shader-toy -api vulkan --test-mode`                                                                                      | Vulkan                                                        | Nothing                                                                                                                                                               |
| `triangle`                       | `triangle -api vulkan --test-mode`                                                                                        | Vulkan                                                        | 2 hashes                                                                                                                                                              |

The table does not record the values of the hashes.
Once a change edits an example or its shader code, the row for that example no longer says what a correct run produces.
For instance, the edit that removes DXIL from `reflection-api` removes the layouts for DXIL, which are about half of what the example printed.

The following remarks say what the runs do not establish:

- Every run was on Windows, so no run shows that an example works on Linux.
- No run shows that an example can present a frame to a window, as [Test Mode](#test-mode) explains.
- No run inspected a rendered frame.
  The runs of `model-viewer`, `ray-tracing-pipeline`, `shader-toy`, and `triangle` show that each example initialized, compiled its shader code, and submitted one frame without an error that slang-rhi returned.
  The hashes show only that each example composed its shader program.
- The run of `platform-test` created no window, so it exercised none of the window library that the example exists to test.
- `hello-world` exits with code 0 when it cannot initialize Vulkan, so the sums that it printed are the evidence that it ran its shader code.
- The run of `shader-coverage-backends` exercised its `vulkan` path only.
  We did not run its `cpu` path, its `cuda` path, or its `metal` path.
- `gpu-printing` ran on the device that slang-rhi created for the default device type, and the run did not report which rendering API that device used.
  The machine supports Direct3D 12, so the run does not show that the example works on Vulkan.
  As a partial substitute, `slangc kernels.slang -target spirv -entry computeMain -stage compute -o <file>`, run in the example's directory, compiled its shader code to SPIR-V without a diagnostic.
- `reflection-parameter-blocks` creates a Vulkan compute pipeline with the pipeline layout that it built, so that Vulkan's validation layer can report a mismatch, and it does not check the result of the call.
  The example does not turn the validation layer on, and slang-rhi turns it on only for host code that asks for slang-rhi's debug layers, which this example does not do.
  The run in the table therefore shows only that the example compiled its shader code and built the layout.

We ran `reflection-parameter-blocks` a second time with the validation layer on, to see what the layer reports.
For that run, the environment variable `VK_INSTANCE_LAYERS` held `VK_LAYER_KHRONOS_validation`, which turned on the validation layer of the Vulkan SDK 1.4.313.2 that the machine has.
The run exited with code 0.
The layer reported five errors, all with the identifier `VUID-vkDestroyDevice-device-05137`: slang-rhi destroys the device while one shader module and four descriptor set layouts that the example created still exist.
The layer reported nothing about the pipeline or its layout.

This document sets no check that a later change has to run on the examples.
The plan's procedure for a removal names none either: it asks that the tests that the fork retains pass.
Upstream's continuous integration runs twelve examples through `.github/workflows/ci-examples.sh`, and the plan does not say whether the fork's continuous integration does.
An author who wants to repeat a run can use the command in the table, on a machine and a build like the ones that this section describes, and the remarks above say what such a run shows.

## The Examples Not Marked for Deletion

This section has one subsection for each example that is marked to keep, in alphabetical order, then one for the conditionally kept coverage examples, and then one for each undecided example.
Each subsection says what the example demonstrates, and then covers two matters:

- **What the host code assumes.**
  The host code of an example assumes things about its shader code: the names of files, entry points, types, and parameters, and sometimes bindings, layouts, or a property of the code that the compiler generates.
  A port that rewrites a declaration on which such an assumption rests also changes the host code to match, and a change to the compiler that breaks such an assumption has to do the same.
  Each list holds the assumptions that we found by reading the host code, so a list can lack an assumption that the reading missed.
- **The edits that cuts require.**
  For each cut beside which the table under [The Cuts](#the-cuts) names the example in the column **Edits**, the subsection says what the author of the change that makes the cut has to do to the example.
  An edit includes the comments and the `README.md` text that describe what the edit removes, and a subsection names such text where we found it.

Some text in these examples was already out of date at the fork point, and no cut changes that.
The `README.md` files of `gpu-printing`, `ray-tracing-pipeline`, and `triangle`, and comments in `model-viewer/main.cpp` and `triangle/main.cpp`, say that the example uses Direct3D 11 or the library in `tools/gfx`, although the host code of each uses slang-rhi.
This document does not ask a change to correct that text.

### `cpu-shader-llvm`

`cpu-shader-llvm` runs a compute shader on the CPU through the LLVM emitter.
The build can make two executables from the example, and each one renders a fractal and writes it to an image file:

- `cpu-shader-llvm-jit` compiles the shader code through the compilation API when it runs, for the target `SLANG_SHADER_HOST_CALLABLE`, and it calls the compiled code in memory.
- For `cpu-shader-llvm-link`, the build compiles the shader code to an object file with `slangc -target shader-object-code`, and it links that object file into the executable.

The build includes the example only when the build target `slang-llvm` exists, and it makes `cpu-shader-llvm-link` only when the build option `SLANG_ENABLE_SLANGC` is set.

The host code of both executables assumes the following:

- The shader code is the file `shader.slang`, with a compute entry point named `renderMandelbrotFractal`.
  `jit.cpp` loads the file and finds the entry point by those names, and the build passes the file to `slangc` for `cpu-shader-llvm-link`.
- For a compute entry point, the code that the LLVM emitter generates has a function whose name is the name of the entry point followed by `_Group`, and that function runs one thread group.
  Both executables call `renderMandelbrotFractal_Group`.
- That function takes the ID of the thread group, a pointer to the `uniform` parameters of the entry point, and a pointer to the global shader parameters.
- The global shader parameters form one structure, in the order of their declarations, in which a `RWStructuredBuffer` is a pointer and a count, and a `ConstantBuffer` is a pointer.
  The host code declares C++ structures to match, for the global shader parameters, for the `uniform` parameters of the entry point, and for the contents of the constant buffer.

The cut of the emitters and downstream compilers may require the following edits:

- The host code of `cpu-shader-llvm-jit` sets the compiler option `CompilerOptionName::EmitCPUMethod` to `SLANG_EMIT_CPU_VIA_LLVM`, which chooses the LLVM emitter over the C++ emitter.
  If the change removes that compiler option, it removes the setting from `jit.cpp`.
- The build passes the option `-emit-cpu-via-llvm` to `slangc`, for the same purpose.
  If the change removes that option of `slangc`, it removes the option from the example's `CMakeLists.txt`.
- The shader code declares a parameter of type `ConstantBuffer<MyConstantParams, ScalarDataLayout>`, which names a family of layout rules.
  The cut leaves two families of layout rules, and the plan does not name them.
  If scalar layout is not one of the two, the change removes the type argument `ScalarDataLayout` from `shader.slang`.
  Removing the type argument changes the rules that lay out the contents of the constant buffer, which are one `int2`, so the author of the change also checks that the C++ structure `MyConstantParams` in `jit.cpp` and in `link.cpp` still matches.

### `hello-world`

`hello-world` runs a compute shader that adds two buffers, and it prints the sums.
Its host code calls Vulkan directly, without slang-rhi, and upstream's user's guide presents the example in its chapter on getting started.

The host code assumes the following:

- The shader code is the file `hello-world.slang`, with an entry point named `computeMain`.
  The host code loads the file and finds the entry point by those names.
- The compiler gives the bindings 0, 1, and 2 of descriptor set 0, in the order of the declarations, to the three buffers that the shader code declares as global shader parameters.
  The host code declares three storage buffers at those bindings, and it does not use reflection.
- The compiler names the entry point `main` in the SPIR-V code, which is the name that the host code gives to Vulkan.

The cut of the capability system may require an edit.
The host code passes the profile name `spirv_1_5` to `IGlobalSession::findProfile`, and it assigns the result to the field `profile` of its target description.
Inside the compiler, a profile stands for a set of capabilities, which `Profile::getCapabilityName` in `source/slang/slang-profile.cpp` computes.
If, after the change that makes the cut, `findProfile` no longer exists or no longer accepts that name, the change removes the call and the assignment from `main.cpp`, which leaves the target description without a profile.

### `platform-test`

`platform-test` opens a window, prints the window events that it receives, and clears the window each frame.
It tests the window library in `tools/platform`, on which every example that opens a window depends, and it has no shader code.
No cut requires an edit.

### `ray-tracing-pipeline`

`ray-tracing-pipeline` renders a small scene with a ray-tracing pipeline, and it displays the result with a vertex shader and a fragment shader.
Its host code composes two shader programs from one module: one with a ray generation entry point, a miss entry point, and two closest-hit entry points, and one with the vertex and fragment entry points.
It runs the first through slang-rhi's ray-tracing pipelines, acceleration structures, and shader tables.

The host code assumes the following:

- The shader code is the file `shaders.slang`, which the host code loads by that name.
- The shader code has entry points with the following six names, by which the host code finds them:
  - `rayGenShader`
  - `missShader`
  - `closestHitShader`
  - `shadowRayHitShader`
  - `vertexMain`
  - `fragmentMain`
- The shader code declares shader parameters with the following five names, and the host code sets each of them through slang-rhi's `ShaderCursor`, by its name:
  - `resultTexture`
  - `uniforms`
  - `sceneBVH`
  - `primitiveBuffer`
  - `t`
- The layouts of the structures `Uniforms` and `Primitive` in the shader code match the C++ structures of the same names.
  The host code writes the parameter `uniforms` as one block of bytes, and it fills `primitiveBuffer` with an array of the C++ structure `Primitive`.
- The shader code declares the user-defined semantic `POSITION` on the vertex input, and the host code describes the vertex input to slang-rhi by that name.

No cut requires an edit.
The change that makes the cut of `RayQuery` and `HitObject` deletes `ray-tracing`, so `ray-tracing-pipeline` becomes the fork's only example of hardware ray tracing.

### `reflection-api`

`reflection-api` compiles two small shader programs and prints what the reflection API reports about them: their parameters, the types of those parameters, and the layout of each parameter for each target.
It runs no shader code.
The chapter on reflection in upstream's user's guide, `docs/user-guide/09-reflection.md`, presents the host code of the example.

The host code creates a session with two targets, and it asks for the layout of each shader program for each target through `IComponentType::getLayout`.
It also reports the stages that use each parameter, through `IComponentType::getEntryPointMetadata`, which compiles the entry point for the target, and `IMetadata::isParameterLocationUsed`.

The host code assumes the following:

- The shader code is the two files `raster-simple.slang` and `compute-simple.slang`, which the host code loads by those names.
  The host code takes the entry points of each module by index, so it assumes no name of an entry point.
- Each constant that the shader code declares outside every function and type carries both the `static` modifier and the `const` modifier.
  The host code finds the constants to report by those two modifiers.
- The value of each such constant occupies four bytes, which is the size that the host code checks for and reads.

The cuts require the following edits:

- **Emitters and downstream compilers.**
  The example reflects each shader program for `SLANG_DXIL` and for `SLANG_SPIRV`.
  The change that removes the DXIL target removes the entry for `SLANG_DXIL` from the array `kTargets` in `main.cpp`, which leaves SPIR-V as the only target.
- **Capability system.**
  The vertex and fragment entry points in `raster-simple.slang` carry `[require(hlsl_spirv, sm_6_0)]`.
  The change removes that attribute from both, because the attribute states a requirement in terms of capabilities.
  Each entry of `kTargets` also holds the profile name `sm_6_0`, which the host code passes to `IGlobalSession::findProfile`.
  If, after the change, `findProfile` no longer exists or no longer accepts that name, the change removes the field `profile` from the entries of `kTargets`, and it removes the call to `findProfile` and the assignment of its result to the target description.
- **Matrix layout modes.**
  The example prints the result of `TypeLayoutReflection::getMatrixLayoutMode` for each matrix type.
  If the change removes that method from the public API, it removes the call and the function `printMatrixLayoutMode` from `main.cpp`.

One more edit can come from any change, as the remarks under [The Cuts](#the-cuts) say.
The host code names enumerators of nine public enumerations.
The struct `ReflectingPrinting` in `main.cpp` ends with eight printing functions, one for each of eight enumerations, and each function names enumerators of its enumeration:

- `printTypeKind`, for `slang::TypeReflection::Kind`
- `printResourceShape`, for `SlangResourceShape`
- `printResourceAccess`, for `SlangResourceAccess`
- `printLayoutUnit`, for `slang::ParameterCategory`
- `printStage`, for `SlangStage`
- `printTargetFormat`, for `SlangCompileTarget`
- `printScalarType`, for `slang::TypeReflection::ScalarType`
- `printMatrixLayoutMode`, for `SlangMatrixLayoutMode`

The host code also names enumerators outside those eight functions:

- Two enumerators of `SlangCompileTarget`, in the array `kTargets`
- Enumerators of `slang::TypeReflection::Kind`, of `SlangResourceShape`, of `slang::ParameterCategory`, and of `SlangStage`, in other member functions of `ReflectingPrinting`
- `slang::Modifier::Const` and `slang::Modifier::Static`, which are enumerators of the ninth enumeration, `slang::Modifier::ID`, where the host code finds the constants to report

A change that removes an enumerator that `main.cpp` names removes each use of the name from `main.cpp`.

We do not mark `reflection-api` for deletion, although the changes that make three cuts edit it.
Taken together, the edits remove one of its two targets, an attribute on two entry points, and the names of removed enumerators, and they may remove the profile name and one method call with its printing function.
They leave the rest of the code that walks the reflection data as it is.
What the example demonstrates is the reflection API, which the fork retains.
The second table under [What the Examples Call in the Public API](#what-the-examples-call-in-the-public-api) shows that `reflection-api` calls more methods of the reflection API than all the other examples in that table together.

### `reflection-parameter-blocks`

`reflection-parameter-blocks` builds a Vulkan pipeline layout from the reflection of a shader program whose parameters are four `ParameterBlock`s.
It then creates a compute pipeline with that layout, so that Vulkan's validation layer can report a layout that does not match the compiled code.
The example does not turn that layer on itself, and the text after the table under [Results](#results) says what a run with the layer on reported.
Its host code takes a Vulkan device from slang-rhi, through `IDevice::getNativeDeviceHandles`, and then calls Vulkan directly.
It reads the layout through the methods of `TypeLayoutReflection` that describe a type layout as descriptor sets, descriptor ranges, binding ranges, and sub-object ranges.

The host code assumes the following:

- The shader code is the file `shader.slang`, which the host code loads by that name.
- The first entry point that the module defines is a compute entry point.
  The host code asks for the code of entry point 0, and it creates a compute pipeline with that code.
- The compiler names the entry point `main` in the SPIR-V code, which is the name that the host code gives to Vulkan.

The host code takes everything else that it knows about the shader code from reflection.

The cut of `tools/gfx` requires one edit.
`vulkan-api.h` includes `slang-gfx.h`, from which the example takes two types.
`gfx::Result` is the result type of functions in `vulkan-api.h` and in `vulkan-api.cpp`.
`gfx::IDevice` is the parameter type of a function `initFromGFX`, which the header declares and nothing defines.
The example links no code from `tools/gfx`.
The change deletes the declaration of `initFromGFX`, replaces `gfx::Result` with `SlangResult`, of which `gfx::Result` is an alias, in both files, and removes the include.

### `shader-toy`

`shader-toy` runs an effect in the style of the Shader Toy web site as a fragment shader.
The example demonstrates composition through generics.
The module `shader-toy.slang` declares an interface for effects, a vertex entry point, and a fragment entry point that is generic over a type that conforms to that interface.
It also declares a generic compute entry point, which the host code does not use.
The module `example-effect.slang` imports the first module and declares an effect type.
The host code loads both modules, composes the vertex and fragment entry points into a shader program, finds the effect type by name through `ShaderReflection::findTypeByName`, and specializes the shader program to that type through `IComponentType::specialize`.
Among the examples that are not marked for deletion, `shader-toy` is the only one whose host code calls `IComponentType::specialize`.

The host code assumes the following:

- The shader code is the two files `shader-toy.slang` and `example-effect.slang`, which the host code loads by those names.
- `shader-toy.slang` has entry points named `vertexMain` and `fragmentMain`, by which the host code finds them.
- `example-effect.slang` declares a type named `ExampleEffect`, by which the host code finds it.
- The `cbuffer` named `ShaderToyUniforms` is the first global shader parameter that `shader-toy.slang` declares, and its layout matches the C++ structure `Uniforms`.
  The host code asks slang-rhi for the shader object at offset zero of the root shader object, and it writes the uniform data into that object as one block of bytes.
- The shader code declares the user-defined semantic `POSITION` on the vertex input, and the host code describes the vertex input to slang-rhi by that name.

No cut requires an edit.

### `triangle`

`triangle` draws one triangle with a vertex shader and a fragment shader.
Its host code is a commented walk through the smallest use of the compilation API: it loads a module, finds two entry points by name, composes them into a shader program, and hands the shader program to slang-rhi.

The host code assumes the following:

- The shader code is the file `shaders.slang`, with entry points named `vertexMain` and `fragmentMain`.
  The host code loads the file and finds the entry points by those names.
- The shader code has a `cbuffer` named `Uniforms` with a field named `modelViewProjection`.
  The host code sets the transformation matrix through slang-rhi's `ShaderCursor`, by those two names.
- The shader code declares the user-defined semantics `POSITION` and `COLOR` on the fields of the structure that holds the vertex inputs.
  The host code describes the vertex inputs to slang-rhi by those two names.

No cut requires an edit.

### The Conditionally Kept Coverage Examples

The conditionally kept coverage examples demonstrate coverage instrumentation, and they are marked to keep on the condition that the remarks under [The Cuts](#the-cuts) describe.
Each one demonstrates a different way to bind the buffer that holds the counters:

- `shader-coverage-backends` runs one small compute shader without slang-rhi, through one of its four paths.
- `shader-coverage-bvh-traversal` runs a ray traversal as a compute shader, and it tells the compiler which binding to give the counter buffer.
- `shader-coverage-image-pipeline` runs an image-processing pipeline as a compute shader, and it lets the compiler choose the binding of the counter buffer.

The last two examples bind the counter buffer through the part of slang-rhi that `slang-rhi/synthetic-bindings.h` declares.

The host code assumes the following:

- Each example has an entry point named `computeMain`, by which the host code finds it.
  The host code of `shader-coverage-backends` loads the module `hello-coverage` by that name, and the host code of the other two loads the files `bvh_traverse.slang` and `pipeline.slang` by those names.
- In `shader-coverage-backends`, the compiler gives the bindings 0 and 1 of descriptor set 0 to the two buffers that the shader code declares, and it names the entry point `main` in the SPIR-V code.
  The `vulkan` path declares the two buffers at those bindings without reflection.
- In `shader-coverage-backends`, the compiler puts the counter buffer in a descriptor set other than set 0.
  The `vulkan` path fails when the compiler reports set 0 for the counter buffer.
- In `shader-coverage-backends`, line 16 and line 26 of `hello-coverage.slang` hold the two statements whose hit counts the host code checks.
  A change that moves those statements has to change the line numbers in `main.cpp` and in the example's `README.md`.
- In `shader-coverage-bvh-traversal` and `shader-coverage-image-pipeline`, the shader code declares buffers by the names that the host code passes to `ShaderCursor`.
  The host code does not depend on the binding numbers of those buffers.
- In the same two examples, the layout of each structure in the shader code matches the C++ structure of the same name, because the host code fills the buffers with arrays of the C++ structures.
- In `shader-coverage-bvh-traversal`, binding 0 of descriptor set 1 is free for the counter buffer, which is where the host code asks the compiler to put it.
  That binding is free because the buffers that the shader code declares are all in descriptor set 0.

The cuts require the following edits:

- **Emitters and downstream compilers, in `shader-coverage-backends`.**
  The `cpu` path compiles through the C++ emitter and a C++ compiler, because the compiler does not instrument code that it generates for the CPU through the LLVM emitter.
  The `cuda` path and the `metal` path need the CUDA emitter and the Metal emitter.
  A change that removes one of those emitters removes the path that needs it.
  The plan lists the removal of the emitters as one removal, so the text after this list describes the three paths together.
  After the edit, the example does nothing useful in a build that finds no Vulkan loader, because the build compiles the `vulkan` path only when it finds one.
- **Emitters and downstream compilers, in the other two examples.**
  The `CMakeLists.txt` file of each one names the build target `slang-glslang` as an optional requirement.
  That build target provides the step of the route to SPIR-V through GLSL that turns GLSL into SPIR-V, and it also provides the validation and the optimization of SPIR-V.
  The cut removes that route.
  If the change removes the build target, it removes the requirement from both files.
  The host code of each one also sets the compiler option `EmitSpirvDirectly`, which chooses the SPIR-V emitter over the route to SPIR-V through GLSL.
  If the change removes that compiler option, it removes the setting from both `main.cpp` files.
- **Capability system.**
  The host code of all three examples passes the profile name `spirv_1_5` to `IGlobalSession::findProfile`, and it assigns the result to the field `profile` of its target description.
  The rule in the subsection for `hello-world` applies: if `findProfile` no longer exists or no longer accepts that name after the change, the change removes the call and the assignment.
  In `shader-coverage-backends`, the name reaches the call through the parameter `profileName` of `compileWithCoverage`, so the change also removes that parameter and the arguments that the callers pass for it.
  If the `cpu`, `cuda`, and `metal` paths of `shader-coverage-backends` are still present, the same holds for their profile names, `sm_5_0`, `cuda_sm_7_0`, and `metal`.

In `main.cpp` of `shader-coverage-backends`, the `cpu` path, the `cuda` path, and the `metal` path consist of the following:

- The functions `runCpu`, `runCuda`, and `runMetal`, and the function `checkCuda`, which only `runCuda` calls
- The types `CpuUInt3`, `CpuComputeVaryingInput`, `CpuComputeFunc`, and `CpuBufferView`, and the field `CompiledProgram::hostLibrary`, which only the `cpu` path uses
- The three branches in the function `compileWithCoverage` that test for the targets `SLANG_SHADER_HOST_CALLABLE` and `SLANG_PTX`, without the `else` part of the last branch, which the `vulkan` path uses
- The includes for CUDA and for Metal at the head of the file, which the build turns on with preprocessor definitions
- The branches for the three values of `--backend` in `main`, and the text about those values in `printUsage`
- The parts of the comments that describe the three paths, which include most of the comment at the head of the file

Those branches in `compileWithCoverage` hold the example's calls to `IGlobalSession::checkPassThroughSupport`, `setDefaultDownstreamCompiler`, and `setDownstreamCompilerForTransition`, and its call to `IComponentType::getEntryPointHostCallable`.
In the example's `CMakeLists.txt`, the three paths consist of the parts that find and link CUDA and Metal and of the comments about the three paths, and in its `README.md`, of the parts that describe the three paths.

Text outside the example also describes the three paths, and the change corrects it as well:

- The table of the coverage examples in `examples/README.md`, and the paragraph after that table
- One paragraph in the `README.md` of `shader-coverage-bvh-traversal`, and the same paragraph in the `README.md` of `shader-coverage-image-pipeline`

We mark `shader-coverage-backends` to keep on a condition, and not for deletion, although the edit for the emitters and downstream compilers removes three of its four paths.
The edit changes nothing in the `vulkan` path.
What the edit leaves is the only example that binds the counter buffer directly through Vulkan, without slang-rhi.

### `gpu-printing`, Which Is Undecided

`gpu-printing` implements the functions `println` and `printf_` for shader code.
A shader writes each argument into a buffer, and it writes a string as the hash of the string, which the compiler computes for a call to the built-in function `getStringHash`.
The host code reads the buffer back, and it recovers each string from its hash with the list of hashed strings that reflection reports.

Two things about the example are unsettled.
Once a change has acted on a decision about either of them, a dated note at the end of [The Disposition of Each Directory](#the-disposition-of-each-directory) records the decision.

The first is a decision.
The shader code uses the type `String` in the following ways:

- As the type of function parameters, whose arguments are string literals
- As a type argument of generic functions
- As a type that two extensions make conform to interfaces, where the body of each extension calls `getStringHash(this)`

The cut of classes, strings, and COM removes strings.
The plan groups strings with classes, COM, and other features that only code for the host CPU uses, and it does not say whether the cut reaches these uses of `String` in a shader for a GPU.
The maintainer has to decide whether the fork retains `getStringHash` and these uses of `String`, and the decision has to come before the change that makes that cut.
If the fork does not retain them, the change that makes the cut deletes the example.

The second is a fact that we did not establish.
After the cut of the backends of slang-rhi, the example can run only on Vulkan, and the remarks under [Results](#results) explain why the runs at the fork point do not show that it does.
Establishing the fact takes a build that we did not make: one in which the host code asks for the Vulkan device type, or one in which slang-rhi has no Direct3D 12 backend, which is the state that the cut produces.
The author of the change that makes that cut runs the example afterward.
If the example does not run on Vulkan, it needs a repair, and the maintainer decides whether to repair the example or to delete it.

The host code assumes the following:

- The shader code is the file `kernels.slang`, with an entry point named `computeMain`.
  The host code loads the file and finds the entry point by those names.
- The shader code declares a buffer named `gPrintBuffer`, which the host code binds through `ShaderCursor`.
- `printing.slang` and the host code both include the file `gpu-printing-ops.h` through the preprocessor, so that one list defines the operation codes on both sides.
  The new language, as the plan describes it, has no preprocessor, so a port has to share that list in another way.
- The function `spComputeStringHash` computes the same hash as `getStringHash`.
  The host code uses it to match the hashes in the buffer with the strings that reflection reports.

No other cut requires an edit.
The change that makes the cut of compile requests, obfuscation, and record/replay has to leave `spComputeStringHash` declared, as the remarks under [The Cuts](#the-cuts) say.

### `model-viewer`, Which Is Undecided

`model-viewer` loads a model and renders it with a material and a set of lights.
It demonstrates two things: `ParameterBlock`s that the host code fills through slang-rhi's shader objects, and the static specialization of shader code to the types of the material and of the lights.

The specialization goes through two global shader parameters of interface type, `ILightEnv gLightEnv` and `IMaterial gMaterial`.
The host code binds a shader object of a concrete type to each one, and slang-rhi specializes the shader program to those types.
The cut of values of interface type removes that mechanism, so the example cannot remain as it is written.

The maintainer has to decide which of the following the change that makes that cut does, and the decision has to come before the change:

- The change rewrites the example, so that the entry points are generic over the type of the light environment and the type of the material, and the host code specializes the shader program with `IComponentType::specialize`, as `shader-toy` does.
  The rewritten example still demonstrates both things, with generic entry points as the mechanism of the specialization.
- The change deletes the example, as it deletes `shader-object`.

Once a change has acted on the decision, a dated note at the end of [The Disposition of Each Directory](#the-disposition-of-each-directory) records it.

We could not apply the plan's criterion here.
For one of the two things that it demonstrates, the example depends on a feature that a cut removes, and the rewrite reaches into both the shader code and the host code.
`cpu-hello-world` and `ray-tracing` would also need code written again, and we mark them for deletion because another example already demonstrates what the rewriting would preserve.
No other example demonstrates what a rewrite of `model-viewer` would preserve: `model-viewer` is the only example that fills `ParameterBlock`s through slang-rhi's shader objects, and the only one that renders a model that it loads from a file.
Whether that is worth the rewrite is the maintainer's choice.
`shader-object` differs in that it demonstrates nothing but the mechanism that the cut removes.

The host code assumes the following:

- The shader code is the file `shaders.slang`, with entry points named `vertexMain` and `fragmentMain`.
  The host code loads the file and finds the entry points by those names.
- The shader code declares shader parameters and fields by the names that the host code passes to `ShaderCursor`, such as `gViewParams`, `viewProjection`, and `gLightEnv`.
- The shader code declares types by the names that the host code passes to `ShaderReflection::findTypeByName`, such as `PerView`, `SimpleMaterial`, and `PointLight`.
  The host code also composes the name of a specialized generic type from the names `LightPair` and `LightArray`, as in `LightPair<LightArray<PointLight,10>,LightArray<DirectionalLight,2>>`, and it passes that name to the same method.
- The shader code declares the user-defined semantics `POSITION`, `NORMAL`, and `UV` on the vertex inputs, and the host code describes the vertex inputs to slang-rhi by those names.

The host code also uses the model loader and the user-interface code in `tools/platform`.

## The Helper Directories

The following table says what each helper directory holds, what it relies on, and where the build uses it.
The third column leaves out the Slang library and its API, which [What the Examples Call in the Public API](#what-the-examples-call-in-the-public-api) covers.
The rows are in alphabetical order.

| Helper directory         | What the directory holds                                                                                                                                                                                                                                                                                        | What it relies on, besides the Slang library                                                      | Where the build uses it                                                                                                                                                                                                                                                                                                                                                           |
| ------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `example-base`           | The static library `example-base`: a base class for examples that open a window, the parsing of the options `-api` and `--test-mode`, the search for an example's shader code, and the printing of diagnostics and of hashes                                                                                    | slang-rhi, `tools/platform`, the `core` library in `source/core`, and the `stb` image library     | The build links it into every executable that the build function `example` in `examples/CMakeLists.txt` defines. That is every example that has a build target, except `shader-coverage-backends` and the executable `cpu-shader-llvm-link`.                                                                                                                                      |
| `example-main`           | A `main` function that calls the function `exampleMain` of the example. On Windows, when the example raises a structured exception, the `main` function prints a stack trace to the standard output.                                                                                                            | A header of `stacktrace-windows`, which it includes on every platform                             | The build links it into every executable that the build function `example` defines, except where it links `example-winmain`.                                                                                                                                                                                                                                                      |
| `example-winmain`        | A `WinMain` function that calls the function `exampleMain` of the example. When the example raises a structured exception, the `WinMain` function writes a stack trace to the file `log-<example>.txt`.                                                                                                         | `stacktrace-windows`                                                                              | On Windows, the build links it into each executable for which the `CMakeLists.txt` file of the example passes `WIN32_EXECUTABLE` to the build function `example`. Those are the executables of the examples that open a window: `autodiff-texture`, `model-viewer`, `nv-aftermath-example`, `platform-test`, `ray-tracing`, `ray-tracing-pipeline`, `shader-toy`, and `triangle`. |
| `shader-coverage-common` | Code that the conditionally kept coverage examples share. `coverage-counters.h` decodes the counters. `coverage-rhi.h` translates the compiler's description of the counter buffer into the form that slang-rhi takes. `vk_compute_demo.h` and `vk_compute_demo.cpp` run a compute pipeline directly on Vulkan. | `source/core`, the Vulkan headers, and slang-rhi with its header `slang-rhi/synthetic-bindings.h` | The conditionally kept coverage examples all include `coverage-counters.h`. `shader-coverage-bvh-traversal` and `shader-coverage-image-pipeline` include `coverage-rhi.h`. The build compiles `vk_compute_demo.cpp` into `shader-coverage-backends` when it finds a Vulkan loader.                                                                                                |
| `stacktrace-windows`     | The function `exceptionFilter`, which writes the stack trace of a structured exception to a file that its caller passes                                                                                                                                                                                         | The Windows library `dbghelp`                                                                     | On Windows, the build links it into every executable that it links `example-main` or `example-winmain` into.                                                                                                                                                                                                                                                                      |

Three examples do not use a helper directory that the build links into them:

- The host code of `shader-coverage-bvh-traversal` and of `shader-coverage-image-pipeline` includes nothing from `example-base`.
- `reflection-parameter-blocks` defines a `main` function of its own, so the `main` function of `example-main` does not run in it.

The cuts require the following edits to `example-base`:

- **Emitters and downstream compilers.**
  `example-base` sets the compiler option `EmitSpirvDirectly` on the session that slang-rhi creates, which chooses the SPIR-V emitter over the route to SPIR-V through GLSL.
  If the change removes that compiler option, it removes the setting from `example-base.cpp`.
- **Backends of slang-rhi.**
  The functions `parseApiString` and `TestBase::printUsage` in `test-base.cpp` name the device types that the option `-api` accepts, such as `d3d12` and `cuda`, and `printUsage` says that the default on Windows is `d3d12`.
  After the cut, every name except `vulkan` names a device type that slang-rhi cannot create.
  The change removes the other names from both functions, and it corrects the default that `printUsage` states for Windows.
  `printUsage` also states a default for Apple platforms, `metal`, which is one of the names that the change removes.
  This document does not cover Apple platforms, so it leaves what `printUsage` says for them to the author of the change.

## The Port to the New Language

The plan schedules the deletion of the legacy front end for the time when the new front end passes every test that the fork retains.
Shader code that only the legacy front end accepts stops compiling at that time, so the shader code of every example that the fork still has then has to be ported first.

At the fork point, the new front end does not exist, and the repository holds no definition of the new language.
What this section says about the new language and about the new front end comes from the plan.
Those statements record what the plan intended in December 2026, and they can go out of date.

The following table lists forms that the legacy front end accepts, that the new language leaves out according to the plan, and that an example that is not marked for deletion uses.
We chose the rows from the forms that the plan names as left out, as far as we recognized them in the shader code of such an example.
We then searched the shader code of every such example for each row.
Such an example can therefore use a form that the new language does not accept and that the table has no row for.
In the second column, "all thirteen" stands for all the examples that are not marked for deletion.

| Form that the new language leaves out, according to the plan                                               | Examples that use the form                                                         |
| ---------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| A function declared in the C style, with the result type before the name                                   | All thirteen except `platform-test`, which has no shader code                      |
| A variable or parameter declared in the C style, with the type before the name                             | All thirteen except `platform-test`                                                |
| A system-value semantic, such as `SV_DispatchThreadID`                                                     | All thirteen except `platform-test` and `reflection-parameter-blocks`              |
| A global shader parameter declared as an ordinary variable, as in `Texture2D t;` or `uniform Texture2D t;` | All thirteen except `platform-test` and `triangle`                                 |
| `cbuffer`                                                                                                  | `shader-toy`, `triangle`                                                           |
| A user-defined semantic, such as `POSITION`                                                                | `model-viewer`, `ray-tracing-pipeline`, `reflection-api`, `shader-toy`, `triangle` |
| A semantic on a field of a structure                                                                       | `model-viewer`, `reflection-api`, `triangle`                                       |
| An entry point that returns a value                                                                        | `model-viewer`, `ray-tracing-pipeline`, `reflection-api`, `shader-toy`, `triangle` |
| An initializer list in braces                                                                              | `ray-tracing-pipeline`, `shader-toy`                                               |
| A cast in the C style                                                                                      | `ray-tracing-pipeline`                                                             |
| `typedef`                                                                                                  | `model-viewer`                                                                     |
| `static const` outside every function and type                                                             | `reflection-api`                                                                   |
| `::` between an enumeration and one of its cases                                                           | `shader-coverage-bvh-traversal`, `shader-coverage-image-pipeline`                  |
| `[[vk::binding(...)]]`                                                                                     | `shader-coverage-bvh-traversal`, `shader-coverage-image-pipeline`                  |
| The preprocessor                                                                                           | `gpu-printing`                                                                     |
| A compute entry point without `[shader("compute")]`                                                        | `cpu-shader-llvm`                                                                  |

A port also has to change the host code wherever the host code assumes something about a declaration that the port rewrites.
The subsection that covers each example under [The Examples Not Marked for Deletion](#the-examples-not-marked-for-deletion) lists what its host code assumes.

According to the plan, the new front end has a core module of its own, which at first declares fewer built-in types and functions than the core module of the legacy front end.
An example can be ported only when the new core module declares every built-in type and function that the example uses, such as `TraceRay`, `InterlockedAdd`, and `Texture2D`.

## What the Examples Call in the Public API

The plan schedules a reduction of `include/slang.h` to what three clients call: slang-rhi, the tool that runs the fork's GPU tests, and the examples that the fork still has when the reduction is made.
The three tables in this section record what the thirteen examples that are not marked for deletion called at the fork point.
They are a record of the fork point, and not a list of what the reduction has to keep.
To find what the examples still call when the reduction is made, the author of the reduction disregards, in each row, each example and each path of `shader-coverage-backends` that a change has deleted by then.
Each row names the examples that make the call for that purpose.
The tables say nothing about what slang-rhi or the tool that runs the GPU tests calls.

The tables cover the following:

- Each function and method that `include/slang.h` or `include/slang-deprecated.h` declares and that the host code of one of the thirteen examples calls
- Each such function and method that a helper directory calls, where the table names the helper directory
- The targets, the compiler options, and the profile names that the thirteen examples pass to the API
- The options that the build of one of the thirteen examples passes to `slangc`

The tables do not cover the following:

- The calls that slang-rhi makes for an example that uses it
- The structures that the listed functions take and return, and the enumerations other than those for targets and compiler options
- `addRef`, `release`, and `queryInterface`, which every example calls through the smart pointer `Slang::ComPtr`

In the tables, "all thirteen" stands for all the examples that are not marked for deletion.

The tables name each function and method as the host code writes it.
Some of those names are inline functions in `include/slang.h`, whose bodies call functions or methods that the tables do not list:

- `slang::createGlobalSession` calls the function `slang_createGlobalSession2`, which the library exports.
- `ISlangSharedLibrary::findFuncByName` calls the virtual method `findSymbolAddressByName`.
- Each method in the second table calls, directly or through another inline method, functions that the library exports and whose names begin with `spReflection`.
  `include/slang-deprecated.h` declares those functions.
  For example, `TypeReflection::getName` calls `spReflectionType_GetName`.

A reduction that keeps a listed name also has to keep what the name calls.
Every other name in the first table is a virtual method of an interface, or a function that the library exports under that name.

We made the tables by matching the names that the two headers declare against the host code, and then reading each match to find the type of the object on which the code calls the method.

The first table lists the functions and methods of the compilation API.

| Function or method                                                 | Examples and helper directories that call it                                                                                                                 |
| ------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `slang::createGlobalSession`                                       | `cpu-shader-llvm`, `hello-world`, `reflection-api`, and the conditionally kept coverage examples                                                             |
| `IGlobalSession::findProfile`                                      | `hello-world`, `reflection-api`, and the conditionally kept coverage examples                                                                                |
| `IGlobalSession::createSession`                                    | `cpu-shader-llvm`, `hello-world`, `reflection-api`, and the conditionally kept coverage examples                                                             |
| `IGlobalSession::checkPassThroughSupport`                          | `shader-coverage-backends`, in its `cpu` path and its `cuda` path only                                                                                       |
| `IGlobalSession::setDefaultDownstreamCompiler`                     | `shader-coverage-backends`, in its `cpu` path only                                                                                                           |
| `IGlobalSession::setDownstreamCompilerForTransition`               | `shader-coverage-backends`, in its `cpu` path only                                                                                                           |
| `ISession::loadModule`                                             | All thirteen except `platform-test`                                                                                                                          |
| `ISession::createCompositeComponentType`                           | All thirteen except `gpu-printing` and `platform-test`                                                                                                       |
| `IModule::findEntryPointByName`                                    | `cpu-shader-llvm`, `gpu-printing`, `hello-world`, `model-viewer`, `ray-tracing-pipeline`, the conditionally kept coverage examples, `shader-toy`, `triangle` |
| `IModule::getDefinedEntryPointCount`                               | `reflection-api`, `reflection-parameter-blocks`                                                                                                              |
| `IModule::getDefinedEntryPoint`                                    | `reflection-api`, `reflection-parameter-blocks`                                                                                                              |
| `IModule::getModuleReflection`                                     | `reflection-api`                                                                                                                                             |
| `IEntryPoint::getFunctionReflection`                               | `reflection-api`                                                                                                                                             |
| `IComponentType::getLayout`                                        | `gpu-printing`, `model-viewer`, `reflection-api`, `reflection-parameter-blocks`, `shader-toy`                                                                |
| `IComponentType::link`                                             | `gpu-printing`, `reflection-api`, `reflection-parameter-blocks`, the conditionally kept coverage examples, `shader-toy`                                      |
| `IComponentType::specialize`                                       | `shader-toy`                                                                                                                                                 |
| `IComponentType::getEntryPointCode`                                | `hello-world`, `reflection-parameter-blocks`, `shader-coverage-backends`                                                                                     |
| `IComponentType::getEntryPointHostCallable`                        | `cpu-shader-llvm`, and `shader-coverage-backends` in its `cpu` path only                                                                                     |
| `IComponentType::getEntryPointMetadata`                            | `reflection-api`, and the conditionally kept coverage examples                                                                                               |
| `IComponentType::getEntryPointHash`                                | `example-base`, when `gpu-printing`, `hello-world`, `model-viewer`, `ray-tracing-pipeline`, or `triangle` runs in test mode                                  |
| `IMetadata::isParameterLocationUsed`                               | `reflection-api`                                                                                                                                             |
| `ISlangCastable::castAs`, on an `IMetadata`                        | The conditionally kept coverage examples, and `shader-coverage-common`                                                                                       |
| `ICoverageTracingMetadata::getCounterCount`                        | The conditionally kept coverage examples                                                                                                                     |
| `ICoverageTracingMetadata::getBufferInfo`                          | The conditionally kept coverage examples                                                                                                                     |
| `ICoverageTracingMetadata::getEntryCount`                          | The conditionally kept coverage examples                                                                                                                     |
| `ICoverageTracingMetadata::getEntryInfo`                           | The conditionally kept coverage examples                                                                                                                     |
| `ISyntheticResourceMetadata::getResourceCount`                     | `shader-coverage-backends`, and `shader-coverage-common` for `shader-coverage-bvh-traversal` and `shader-coverage-image-pipeline`                            |
| `ISyntheticResourceMetadata::getResourceInfo`                      | `shader-coverage-backends`, and `shader-coverage-common` for `shader-coverage-bvh-traversal` and `shader-coverage-image-pipeline`                            |
| `slang_writeCoverageManifestJson`                                  | The conditionally kept coverage examples                                                                                                                     |
| `ISlangSharedLibrary::findFuncByName`                              | `cpu-shader-llvm`, and `shader-coverage-backends` in its `cpu` path only                                                                                     |
| `ISlangBlob::getBufferPointer`                                     | All thirteen except `platform-test`, each in its own host code or through `example-base`                                                                     |
| `ISlangBlob::getBufferSize`                                        | `hello-world`, `reflection-api`, `reflection-parameter-blocks`, the conditionally kept coverage examples, and `example-base` when it prints a hash           |
| `spComputeStringHash`, which `include/slang-deprecated.h` declares | `gpu-printing`                                                                                                                                               |

The second table lists the methods of the reflection API.
The host code of the examples also uses two aliases that `include/slang.h` declares: `ProgramLayout` for `ShaderReflection`, and `EntryPointLayout` for `EntryPointReflection`.

| Type                       | Methods                                                                                                                                                                                                                                                        | Examples that call them                         |
| -------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------- |
| `ShaderReflection`         | `findTypeByName`                                                                                                                                                                                                                                               | `model-viewer`, `shader-toy`                    |
| `ShaderReflection`         | `getEntryPointCount`, `getEntryPointByIndex`                                                                                                                                                                                                                   | `reflection-api`, `reflection-parameter-blocks` |
| `ShaderReflection`         | `getGlobalParamsVarLayout`                                                                                                                                                                                                                                     | `reflection-api`                                |
| `ShaderReflection`         | `getGlobalParamsTypeLayout`                                                                                                                                                                                                                                    | `reflection-parameter-blocks`                   |
| `ShaderReflection`         | `getHashedStringCount`, `getHashedString`                                                                                                                                                                                                                      | `gpu-printing`                                  |
| `EntryPointReflection`     | `getStage`                                                                                                                                                                                                                                                     | `reflection-api`, `reflection-parameter-blocks` |
| `EntryPointReflection`     | `getVarLayout`, `getResultVarLayout`, `getComputeThreadGroupSize`, `usesAnySampleRateInput`                                                                                                                                                                    | `reflection-api`                                |
| `EntryPointReflection`     | `getTypeLayout`                                                                                                                                                                                                                                                | `reflection-parameter-blocks`                   |
| `TypeLayoutReflection`     | `getElementTypeLayout`, `getSize`                                                                                                                                                                                                                              | `reflection-api`, `reflection-parameter-blocks` |
| `TypeLayoutReflection`     | `getName`, `getKind`, `getType`, `getCategoryCount`, `getCategoryByIndex`, `getAlignment`, `getStride`, `getFieldCount`, `getFieldByIndex`, `getMatrixLayoutMode`, `getContainerVarLayout`, `getElementVarLayout`, `getResourceShape`, `getResourceResultType` | `reflection-api`                                |
| `TypeLayoutReflection`     | `getDescriptorSetDescriptorRangeCount`, `getDescriptorSetDescriptorRangeType`, `getDescriptorSetDescriptorRangeDescriptorCount`, `getSubObjectRangeCount`, `getSubObjectRangeBindingRangeIndex`, `getBindingRangeType`, `getBindingRangeLeafTypeLayout`        | `reflection-parameter-blocks`                   |
| `VariableLayoutReflection` | `getName`, `getTypeLayout`, `getCategoryCount`, `getCategoryByIndex`, `getOffset`, `getBindingSpace`, `getSemanticName`, `getSemanticIndex`                                                                                                                    | `reflection-api`                                |
| `TypeReflection`           | `getName`                                                                                                                                                                                                                                                      | `model-viewer`, `reflection-api`                |
| `TypeReflection`           | `getKind`, `getFieldCount`, `getFieldByIndex`, `getElementType`, `getElementCount`, `getRowCount`, `getColumnCount`, `getScalarType`, `getResourceShape`, `getResourceAccess`, `getResourceResultType`                                                         | `reflection-api`                                |
| `VariableReflection`       | `getName`, `getType`, `findModifier`, `getDefaultValueBlob`                                                                                                                                                                                                    | `reflection-api`                                |
| `DeclReflection`           | `getChildren`, `asVariable`                                                                                                                                                                                                                                    | `reflection-api`                                |
| `FunctionReflection`       | `getName`                                                                                                                                                                                                                                                      | `reflection-api`                                |

The third table lists the targets, the compiler options, and the profile names that the thirteen examples pass to the API, and the options that the build of `cpu-shader-llvm` passes to `slangc`.
The cut of the emitters and downstream compilers removes the targets `SLANG_DXIL`, `SLANG_PTX`, and `SLANG_METAL`, and it removes the C++ emitter as a way to reach `SLANG_SHADER_HOST_CALLABLE`.

| Kind of value                             | Values                                                                                      | Examples and helper directories that use them                                                       |
| ----------------------------------------- | ------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Target                                    | `SLANG_SPIRV`                                                                               | `hello-world`, `reflection-api`, and the conditionally kept coverage examples                       |
| Target                                    | `SLANG_SHADER_HOST_CALLABLE`, through the LLVM emitter                                      | `cpu-shader-llvm`                                                                                   |
| Target                                    | `SLANG_DXIL`                                                                                | `reflection-api`                                                                                    |
| Target                                    | `SLANG_SHADER_HOST_CALLABLE` through the C++ emitter, `SLANG_PTX`, `SLANG_METAL`            | `shader-coverage-backends`, in its `cpu` path, its `cuda` path, and its `metal` path, in that order |
| Enumerator of `slang::CompilerOptionName` | `EmitSpirvDirectly`                                                                         | `example-base`, `shader-coverage-bvh-traversal`, `shader-coverage-image-pipeline`                   |
| Enumerator of `slang::CompilerOptionName` | `DebugInformation`                                                                          | `example-base`, outside test mode                                                                   |
| Enumerator of `slang::CompilerOptionName` | `EmitCPUMethod`                                                                             | `cpu-shader-llvm`                                                                                   |
| Enumerator of `slang::CompilerOptionName` | `TraceCoverage`, `TraceCoverageCounterByteWidth`                                            | The conditionally kept coverage examples                                                            |
| Enumerator of `slang::CompilerOptionName` | `TraceFunctionCoverage`, `TraceBranchCoverage`, `TraceCoverageBoolean`                      | `shader-coverage-bvh-traversal`, `shader-coverage-image-pipeline`                                   |
| Enumerator of `slang::CompilerOptionName` | `TraceCoverageBinding`                                                                      | `shader-coverage-bvh-traversal`                                                                     |
| Profile name                              | `spirv_1_5`                                                                                 | `hello-world`, and the conditionally kept coverage examples                                         |
| Profile name                              | `sm_6_0`                                                                                    | `reflection-api`                                                                                    |
| Profile name                              | `sm_5_0`, `cuda_sm_7_0`, `metal`                                                            | `shader-coverage-backends`, in its `cpu` path, its `cuda` path, and its `metal` path, in that order |
| Option of `slangc`                        | `-load-core-module`, `-target shader-object-code`, `-emit-cpu-via-llvm`, `-O3`, `-g0`, `-o` | The build of `cpu-shader-llvm`                                                                      |
