# The Test Manifest

The _test manifest_ is the file `tests/manifest.tsv`.
It has one row for each file under `tests/` that has tests or that tests can use as source code, and [Which Files Have a Row](#which-files-have-a-row) says exactly which files those are.
A row gives the _disposition_ of its file, which says what we still have to do with the file, and the _reason codes_ of the file, which say why.

This document uses the terms that [`README.md`](README.md) defines, such as _legacy front end_, _common subset_, and _kept tests_, and the terms of [`tools/run-tests/README.md`](../../tools/run-tests/README.md) for the parts of a test, such as _test directive_.

The manifest says which tests are kept tests: they are the tests of the files whose disposition is `keep`, `port`, or `retarget`.
The compiler is not meant to pass the tests of a file whose disposition is `deferred` or `drop`.
`run-tests`, the test runner in `tools/run-tests`, reads the manifest and does not run those tests, and they are the only tests that the manifest keeps it from running: the manifest does not affect the tests of a file that has another disposition or that has no row.
`slang-test`, the test runner that the fork inherited, does not read the manifest, so it runs those tests as well, and a test that the compiler is not meant to pass can fail there.

The manifest also tells the author of a change which files the change affects: the author of a change that removes a target or a feature from the compiler, or that rewrites tests for the new front end, finds the affected files by their reason codes.
A commit that adds, deletes, renames, or edits a file under `tests/`, or that alters a definition that this document gives or relies on, updates the manifest as well, so that the manifest again has a row for exactly the files that [Which Files Have a Row](#which-files-have-a-row) describes, and each row has the reason codes that the definitions under [Reason Codes](#reason-codes) give it and the disposition that they call for.
Scripts that the maintainer keeps outside this repository derive the rows from the text of the files under `tests/`, by the definitions in this document: they wrote the first version of the manifest, and a later run adds to a row, or takes from it, only the reason codes in which what the scripts derive for the file of that row differs from what they derived for it in the run before, so a reason code that a change added or removed by hand stays as the change left it.

## Which Files Have a Row

A file _has tests_ when it is a test file, as `tools/run-tests/README.md` defines one, with at least one test directive and no `TEST_IGNORE_FILE` line.

A file has exactly one row when all of the following conditions hold, and no other file has a row:

- The file is under `tests/`, and Git does not ignore it.
- The name of the file ends with `.h`, or with one of the suffixes of a test file, which `TEST_FILE_SUFFIXES` in `tools/run-tests/runner.py` lists.
- The file is not a _reference file_ of a cross-compilation test of `slang-test`: a file that does not have tests, and whose name is the name of a file that has tests, followed by `.glsl` or `.hlsl`.

A file that has a row and does not have tests is a _support file_: most support files are modules that tests import and headers that tests include, which we rewrite or delete together with the files that use them.

## The Format

The manifest is a UTF-8 text file whose lines end with a line feed.
`.gitattributes` makes Git check the file out with line feeds on every platform, so that a tool that splits the file at line feeds finds no carriage return at the end of a row, and it marks the file as generated, so that GitHub hides the rows by default in the diff of a change.

The first line of the manifest is a header, which gives the names of the three fields of a row, and each later line is one row, with one tab between its fields:

- `path` is the path of the file, relative to the root of the repository, with forward slashes.
  The rows are sorted by path, and no path appears twice.
- `disposition` is one of `keep`, `port`, `retarget`, `deferred`, and `drop`.
  It is the disposition that the reason codes of the row call for, as [Dispositions](#dispositions) describes.
- `reasons` holds the reason codes of the file, sorted, with a comma and no space between them.
  A row has at least one reason code, it has no reason code more than once, and [Reason Codes](#reason-codes) defines each one.

Paths and reason codes are sorted by the code points of their characters, so `tests/autodiff-dstdlib/` comes before `tests/autodiff/`, and an upper-case letter comes before a lower-case one.
The following lines are the header and a row for an invented file, with `<TAB>` in the place of each tab:

```text
path<TAB>disposition<TAB>reasons
tests/a.slang<TAB>retarget<TAB>legacy-c-function,no-kept-target,target-cpp
```

## Dispositions

The following table lists the five dispositions, in the order that the rule after the table uses:

| Disposition | Meaning                                                                                                                                                                                                                                                                                                            |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `keep`      | The file needs none of the work that the other dispositions name.                                                                                                                                                                                                                                                  |
| `port`      | The file has to be rewritten: in most cases it uses a legacy form, which [Legacy Forms](#legacy-forms) defines, and we rewrite it into the common subset so that its tests can run with the new front end.                                                                                                         |
| `retarget`  | Each test of the file runs on removed targets only, as the meaning of `no-kept-target` under [Removed Targets](#removed-targets) says more exactly. We have to rewrite the test directives of the file to use a kept target.                                                                                       |
| `deferred`  | The file tests, or depends on, a feature or a target that the design leaves out and that may return. The file stays in the repository in case the feature or the target returns, and until then `run-tests` does not run the tests of the file.                                                                    |
| `drop`      | The file tests, or depends on, something that the fork will not support. The file is to be deleted, unless rule R9 of `README.md` keeps it in the repository, as it keeps the tests under `tests/autodiff` and the tests of `RayQuery` and `HitObject`: deleting such a file needs a decision of the maintainer's. |

Each reason code _calls for_ one disposition, which the tables under [Reason Codes](#reason-codes) give, and the disposition of a row is the last one, in the order of the table above, that any of its reason codes calls for.
For example, a row with the reason codes `cut-autodiff`, `legacy-c-function`, and `no-kept-target` has the disposition `deferred`: the three reason codes call for `deferred`, `port`, and `retarget`, and `deferred` is the last of those.
The other two reason codes of that row record that the file still has to be rewritten and retargeted if automatic differentiation returns.
The rule has one exception, which [Legacy Forms](#legacy-forms) explains: on a row that has an `only-legacy-` reason code, a `legacy-` reason code calls for no disposition.

## Reason Codes

A _reason code_ names one fact about a file, and a row can also have a reason code for a fact about another file, as [Reason Codes on Account of Another File](#reason-codes-on-account-of-another-file) describes.
Each row of the tables in this section defines a reason code: it gives the reason code, the disposition that the reason code calls for, and the fact that the reason code names.
The _governing directives_ of a file are its test directives that are not disabled and do not have the option `targets=none`, or, in a file that has no such directive, its disabled directives without that option, so that the row then says what the file needs once its tests are enabled.
The meanings of `no-test-runs`, of the `target-` reason codes, and of `legacy-entry-by-name` speak of every test directive of a file, disabled or not, and every other meaning that speaks of the tests of a file, of its test directives, or of their arguments speaks of the governing directives of the file and of their tests.

| Reason code    | Disposition | Meaning                                                                                                               |
| -------------- | ----------- | --------------------------------------------------------------------------------------------------------------------- |
| `as-is`        | `keep`      | No other reason code applies to the file. A row has this reason code when it has no other, and only then.             |
| `support-file` | `keep`      | The file is a support file.                                                                                           |
| `no-test-runs` | `keep`      | The file has tests, and none of them runs: each of its test directives is disabled, or has the option `targets=none`. |

### Removed Targets

The design keeps two targets, SPIR-V and LLVM host, which this document calls the _kept targets_.
A _removed target_ is any other target that the inherited compiler had, whether or not a change has removed it from the compiler yet.
A test directive _names_ a target in one of three ways: with an argument, such as `-target hlsl`, with an option, such as `targets=dx12`, or with a command that always runs on the target, such as `COMPARE_HLSL`.
A change that removes a target has to edit or delete each directive that names the target, so the meaning of a `target-` reason code speaks of every test directive of the file, disabled or not.
A test directive that has the command `INTERPRET` names LLVM host: the command runs `slangi`, a tool that compiles the file for that target and runs the machine code.

A `target-` reason code calls for `keep`, because the file can also have a test that runs on a kept target, or that needs no target, and `no-kept-target` marks the file that has none.
The meaning of `no-kept-target` speaks of a governing directive whose command is `COMPILE` only in a file that has no other governing directive, because the test of such a directive only builds a module for the tests after it.

| Reason code          | Disposition | Meaning                                                                                                                                                        |
| -------------------- | ----------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `target-hlsl`        | `keep`      | A test directive of the file names HLSL, or DXIL or DXBC, which a downstream compiler makes from HLSL.                                                         |
| `target-glsl`        | `keep`      | A test directive of the file names GLSL, or SPIR-V that a downstream compiler makes from GLSL.                                                                 |
| `target-metal`       | `keep`      | A test directive of the file names Metal.                                                                                                                      |
| `target-wgsl`        | `keep`      | A test directive of the file names WGSL.                                                                                                                       |
| `target-cpp`         | `keep`      | A test directive of the file names C or C++, or code for a CPU that a downstream compiler makes from C++.                                                      |
| `target-cuda`        | `keep`      | A test directive of the file names CUDA or PTX.                                                                                                                |
| `target-torch`       | `keep`      | A test directive of the file names the PyTorch binding.                                                                                                        |
| `target-vm`          | `keep`      | A test directive of the file names the bytecode VM.                                                                                                            |
| `target-llvm-shader` | `keep`      | A test directive of the file names LLVM code for the entry points of a shader, which a CPU runs, and which LLVM host does not include.                         |
| `no-kept-target`     | `retarget`  | The file has governing directives, and each of their tests runs on removed targets only, so none of those tests runs once the removed targets are gone.        |
| `cut-removed-target` | `deferred`  | The file is a test of a removed target itself, such as a test of the code that the compiler emits for that target, so it has nothing to test on a kept target. |

### Features That the Design Leaves Out

A `cut-` reason code names a feature or a target that the design leaves out, and that the file tests or depends on.
The reason code calls for `deferred` when what it names may return, and for `drop` when the fork will not support what it names.
A file can use some of these features without being a test of them, and a rewrite can then take the feature out of the file.
Such a feature has two reason codes, with the same name after their prefixes, such as `cut-namespace` and `legacy-namespace`.
A file that is a test of the feature has the first, a file that merely uses the feature has the second, which [Legacy Forms](#legacy-forms) defines, and no row has both: a row that has the first on account of another file does not have the second.

| Reason code               | Disposition | Meaning                                                                                                                                                                      |
| ------------------------- | ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `cut-autodiff`            | `deferred`  | The file depends on automatic differentiation.                                                                                                                               |
| `cut-dyn`                 | `deferred`  | The file depends on dynamic dispatch through a value whose type is an interface, as with `dyn` or a type conformance.                                                        |
| `cut-ray-query`           | `deferred`  | The file uses `RayQuery`.                                                                                                                                                    |
| `cut-hit-object`          | `deferred`  | The file uses `HitObject`.                                                                                                                                                   |
| `cut-noncopyable`         | `deferred`  | The file marks a type as non-copyable.                                                                                                                                       |
| `cut-language-server`     | `deferred`  | The file is a test of the language server, or it belongs to a workspace that such a test opens.                                                                              |
| `cut-explicit-layout`     | `deferred`  | The file is a test of explicit layout modifiers, such as `register` and `[vk::binding]`.                                                                                     |
| `cut-link-time`           | `deferred`  | Link-time specialization is written with `extern` and `export` declarations, and the file has one other than the `export __extern_cpp` of `undecided-host-export`.           |
| `cut-stage-mesh`          | `deferred`  | The file has a mesh shader, or it uses a mesh-output type.                                                                                                                   |
| `cut-stage-amplification` | `deferred`  | The file has an amplification shader.                                                                                                                                        |
| `cut-stage-hull`          | `deferred`  | The file has a hull shader.                                                                                                                                                  |
| `cut-stage-domain`        | `deferred`  | The file has a domain shader.                                                                                                                                                |
| `cut-stage-geometry`      | `deferred`  | The file has a geometry shader, or it uses a stream-output type.                                                                                                             |
| `cut-coop-vector`         | `deferred`  | The file uses a cooperative vector or a cooperative matrix.                                                                                                                  |
| `cut-preprocessor`        | `deferred`  | The file is a test of the preprocessor.                                                                                                                                      |
| `cut-class`               | `deferred`  | The file declares a `class`, or it allocates an object with `new`.                                                                                                           |
| `cut-string`              | `deferred`  | The file uses the `String` type.                                                                                                                                             |
| `cut-com`                 | `deferred`  | The file declares a COM interface, or it imports or exports a function of a DLL.                                                                                             |
| `cut-capability`          | `deferred`  | The file is a test of the capability system, which `[require(...)]` and the argument `-capability` belong to.                                                                |
| `cut-namespace`           | `drop`      | The file is a test of `namespace` or `using`.                                                                                                                                |
| `cut-glsl-dialect`        | `drop`      | The file is written in GLSL.                                                                                                                                                 |
| `cut-hlsl-dialect`        | `drop`      | The file is a test of behavior that only HLSL source code has.                                                                                                               |
| `cut-language-version`    | `drop`      | The file is a test of how the versions of the legacy language differ, or of a version before 202c, which is the version that the new language starts from.                   |
| `cut-type-param`          | `drop`      | The file declares a global `type_param` or `__generic_value_param`.                                                                                                          |
| `cut-matrix-layout`       | `drop`      | The file is a test of column-major matrix layout.                                                                                                                            |
| `cut-driver-mode`         | `drop`      | A test directive of the file uses a mode of `slangc` that the design leaves out: pass-through to a downstream compiler, repro files, obfuscation, or JSON reflection output. |
| `cut-unscoped-enum`       | `drop`      | The file uses `[UnscopedEnum]` or the argument `-unscoped-enum`.                                                                                                             |
| `cut-bitfield`            | `drop`      | The file declares a bit-field.                                                                                                                                               |
| `cut-init-list`           | `drop`      | The file is a test of C-style initializer lists, such as `S s = {1, 2};`.                                                                                                    |
| `cut-other-form`          | `drop`      | The file is a test of a legacy form that has no reason code of its own, such as `typedef` or a forward declaration.                                                          |

### Legacy Forms

A `legacy-` reason code names something in a file that we have to change when we rewrite the file into the common subset, and in most cases what it names is a _legacy form_: a construct of the legacy language that the new language lacks.
The reason codes do not name every legacy form, so a rewrite can have more to change than the `legacy-` reason codes of a row say.

An `only-legacy-` reason code marks a file whose tests run with the legacy front end only.
It names a construct that the new language allows in its core module only and that nothing in the common subset replaces, so no rewrite brings a file that uses the construct into the common subset.
Nobody rewrites such a file into the common subset, and it leaves the repository together with the legacy front end, so its row has no `legacy-` reason code, with three exceptions: `legacy-capability`, `legacy-matrix-layout`, and `legacy-referenced-module`.
Each of the three names something that the design leaves out of the compiler as a whole, and not only of the new language, so the change that removes it from the compiler has to edit such a file as well.
On the row of such a file, the three reason codes mark the file for that change, and they call for no disposition.

| Reason code                 | Disposition | Meaning                                                                                                                                                                                                   |
| --------------------------- | ----------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `only-legacy-target-switch` | `keep`      | The file uses `__target_switch`, which chooses code by the target that the compiler generates code for.                                                                                                   |
| `only-legacy-intrinsic-asm` | `keep`      | The file uses `__intrinsic_asm`, which gives the text that the compiler emits for a call.                                                                                                                 |
| `legacy-c-function`         | `port`      | The file declares a function in C style, with the result type before the name.                                                                                                                            |
| `legacy-c-variable`         | `port`      | The file declares a local variable, a field, or a parameter in C style, with the type before the name.                                                                                                    |
| `legacy-global-variable`    | `port`      | The file declares a variable at module scope in a form that does not state the category of the variable: with no modifier, with `uniform`, `static`, `static const`, or `groupshared`, or in a `cbuffer`. |
| `legacy-global-varying`     | `port`      | The file declares a varying input or output at module scope, as GLSL does.                                                                                                                                |
| `legacy-system-value`       | `port`      | The file has a system-value semantic, such as `: SV_Position`.                                                                                                                                            |
| `legacy-user-semantic`      | `port`      | The file has a user-defined semantic, such as `: TEXCOORD0`.                                                                                                                                              |
| `legacy-field-semantic`     | `port`      | A field of a `struct` in the file has a semantic.                                                                                                                                                         |
| `legacy-entry-result`       | `port`      | An entry point of the file, other than a compute entry point, returns a value.                                                                                                                            |
| `legacy-compute-result`     | `port`      | A compute entry point of the file returns a value, which no target has a use for.                                                                                                                         |
| `legacy-compute-semantic`   | `port`      | A parameter of a compute entry point of the file has a user-defined semantic, which no target has a use for.                                                                                              |
| `legacy-entry-by-name`      | `port`      | The file marks no function with a `[shader(...)]` attribute, and leaves it to a test directive, disabled or not, or to a tool to find an entry point by the name of the function.                         |
| `legacy-operator`           | `port`      | The file overloads an operator with the `operator` keyword.                                                                                                                                               |
| `legacy-underscore-keyword` | `port`      | The file uses `__init`, `__subscript`, `__include`, `__import`, or `__exported import`.                                                                                                                   |
| `legacy-init-list`          | `port`      | The file uses C-style initializer lists, and is not a test of them.                                                                                                                                       |
| `legacy-namespace`          | `port`      | The file uses `namespace` or `using`, and is not a test of them.                                                                                                                                          |
| `legacy-explicit-layout`    | `port`      | The file uses explicit layout modifiers, and is not a test of them.                                                                                                                                       |
| `legacy-preprocessor`       | `port`      | The file uses the preprocessor, and is not a test of it.                                                                                                                                                  |
| `legacy-language-version`   | `port`      | The file selects a version of the legacy language, with a `#language` directive or with the argument `-std`, and is not a test of language versions.                                                      |
| `legacy-capability`         | `port`      | The file uses the capability system, and is not a test of it.                                                                                                                                             |
| `legacy-matrix-layout`      | `port`      | The file uses a column-major matrix, and is not a test of matrix layout.                                                                                                                                  |
| `legacy-hlsl-source`        | `port`      | The file is HLSL source code: its name ends with `.hlsl` or `.fx`.                                                                                                                                        |
| `legacy-dialect-directive`  | `port`      | Some test directives of the file compile the file as GLSL or as HLSL, with the argument `-allow-glsl` or `-lang`, and the others compile it as Slang.                                                     |
| `legacy-glsl-import`        | `port`      | The file imports the `glsl` module, and nothing else in the file is GLSL.                                                                                                                                 |
| `legacy-referenced-module`  | `port`      | A test directive of the file loads a module with the argument `-r`, which the design leaves out of `slangc`.                                                                                              |
| `legacy-other-form`         | `port`      | The file has a legacy form that has no reason code of its own, such as `typedef`, and its row has no other `legacy-` reason code.                                                                         |

### Undecided Questions

An `undecided-` reason code marks a file whose disposition depends on a question that the maintainer has not decided.
The reason code calls for the first disposition, in the order of the table under [Dispositions](#dispositions), that an answer to the question can give the file, so that the tests go on running until the maintainer decides.

| Reason code                       | Disposition | Meaning                                                                                                                                                                                                           |
| --------------------------------- | ----------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `undecided-interface-typed-value` | `port`      | The file declares a value whose type is an interface, and shows no other sign of dynamic dispatch. The question is whether we rewrite such a file, with `some` or with a generic parameter, or give it `cut-dyn`. |
| `undecided-standard-module`       | `keep`      | The file imports a standard module, such as `slang.neural`. The question is whether the fork keeps the standard modules.                                                                                          |
| `undecided-spirv-debugger-test`   | `keep`      | A test directive of the file has the command `SPVDB_DEBUGGER`, which runs a SPIR-V debugger. The question is whether the fork keeps the tests of that command.                                                    |
| `undecided-other-test-command`    | `keep`      | A test directive of the file has the command `PERFORMANCE_PROFILE` or `DISPATCHER`. The question is whether the fork keeps the tests of those commands.                                                           |
| `undecided-host-export`           | `keep`      | The file declares the entry function of a host program with `export __extern_cpp`. The design leaves out `export` declarations, and the question is whether a host program keeps this one, or what replaces it.   |
| `undecided-literate-source`       | `keep`      | The file is a literate source file: its name ends with `.slang.md`. The question is whether the first version of the new front end reads such files.                                                              |
| `undecided-embedded-target-code`  | `keep`      | A test directive of the file embeds compiled target code in a module, with the argument `-embed-downstream-ir`. The question is whether a serialized module can hold target code.                                 |

### Reason Codes on Account of Another File

A file _uses_ another file when it imports or includes that file, or when one of its test directives, governing or not, has that file as an argument.
The row of a file can have a `cut-`, `only-legacy-`, or `undecided-` reason code on account of another file, and the fact that the reason code names is then a fact about the other file or files:

- A file depends on whatever a file that it uses depends on, so its row has each such reason code that the used file has on its own account, or through a file that it uses in turn.
  The following six reason codes are exceptions, because each one names a fact about the tests of the used file itself, and not about its source code, which the tests of a file that uses it compile as well:
  - `cut-driver-mode`
  - `cut-language-server`
  - `cut-removed-target`
  - `undecided-embedded-target-code`
  - `undecided-other-test-command`
  - `undecided-spirv-debugger-test`
- A support file that other files use exists for those files, so its row has each such reason code, the six included, that the rows of all of those files have.
