#ifndef TEST_TARGET_UTIL_H
#define TEST_TARGET_UTIL_H

#include "core/slang-list.h"
#include "core/slang-render-api-util.h"
#include "core/slang-string.h"
#include "slang.h"

namespace Slang
{

// A target that a `COMPARE_COMPUTE` test line can name in its `targets=` option. There is one bit
// for each target, so that the targets of a test line are a set of bits.
//
// `Vk` is the only target. Its tests run on Vulkan, with SPIR-V that the Slang compiler emits
// directly.
//
// Use a struct wrapped Enum instead of enum class, as `RenderApiFlag` does, so that the values can
// be manipulated as integrals.
struct TestTargetFlag
{
    enum Enum
    {
        Vk = 1 << 0,
        AllOf = Vk, ///< The bit of every target
    };
};
typedef uint32_t TestTargetFlags;

// The description of one target.
struct TestTarget
{
    // The bit of the target.
    TestTargetFlag::Enum flag;

    // The name that the author writes in `targets=`, for example `vk`. It has no comma, because
    // a comma separates the options of a test line.
    const char* label;

    // The render API that the target runs on.
    RenderApiType api;

    // The arguments that select the target in `render-test`. The list ends with a null pointer.
    const char* renderTestArgs[2];
};

// Returns the number of targets, and the target at `index`. The targets have the order of the bits.
Index getTestTargetCount();
const TestTarget& getTestTargetAt(Index index);

// Returns the target that has the bit `flag`. `flag` must have exactly one bit of `AllOf`.
const TestTarget& getTestTarget(TestTargetFlags flag);

// Returns true if the test command accepts the `targets=` option.
//
// The commands that run `render-test` and compare a buffer accept it, because the buffer is the
// same on every target. Commands that check the text from `slangc` do not accept it yet, because
// that text is different on every target.
bool isTargetsOptionSupportedByCommand(const UnownedStringSlice& command);

// Appends the `render-test` arguments of `target` to `ioArgs`.
void appendTestTargetArgs(const TestTarget& target, List<String>& ioArgs);

// Returns the macro definition that `slang-test` passes to the Slang compiler (as
// `-Xslang <definition>`) for the test of `target`. The name of the macro is `TARGETS_` and the
// label in capital letters. For example, `vk` gives `-DTARGETS_VK`. A shader uses the macro to
// pick the code for one target:
//
//     #if defined(TARGETS_VK)
//
// A label has only letters and digits, so the result is a valid macro name.
String getTestTargetDefinition(const TestTarget& target);

// Turns the value of a `targets=` option into a set of targets.
//
// The function ignores white space around the value. The value is one of these:
//
//   all      every target;
//   none     no target, so the line makes no test;
//   <label>  the target with that label.
//
// On success, the function returns `SLANG_OK` and sets `outTargets` to the set. The set of `none`
// is empty, and it is a valid set.
//
// For any other value, the function returns `SLANG_E_INVALID_ARG`, sets `outError`, and leaves
// `outTargets` empty. A value that is wrong must be an error, because a silent skip would leave
// out a test that the author wants.
SlangResult parseTestTargets(
    const UnownedStringSlice& value,
    TestTargetFlags& outTargets,
    String& outError);

} // namespace Slang

#endif
