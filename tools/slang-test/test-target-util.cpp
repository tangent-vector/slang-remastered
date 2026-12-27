#include "test-target-util.h"

#include "core/slang-char-util.h"

namespace Slang
{

// `vk` has the path of the Slang compiler to SPIR-V in its arguments, so a run that changes the
// default path of the suite (`-emit-spirv-via-glsl`) does not change the test.
static const TestTarget kTestTargets[] = {
    {TestTargetFlag::Vk, "vk", RenderApiType::Vulkan, {"-vk", "-emit-spirv-directly", nullptr}},
};

Index getTestTargetCount()
{
    return SLANG_COUNT_OF(kTestTargets);
}

const TestTarget& getTestTargetAt(Index index)
{
    SLANG_ASSERT(index >= 0 && index < getTestTargetCount());
    return kTestTargets[index];
}

const TestTarget& getTestTarget(TestTargetFlags flag)
{
    for (const auto& target : kTestTargets)
    {
        if (TestTargetFlags(target.flag) == flag)
            return target;
    }
    SLANG_ASSERT_FAILURE("The flag is not the bit of one target.");
    return kTestTargets[0];
}

bool isTargetsOptionSupportedByCommand(const UnownedStringSlice& command)
{
    return command == "COMPARE_COMPUTE" || command == "COMPARE_COMPUTE_EX" ||
           command == "COMPARE_RENDER_COMPUTE";
}

void appendTestTargetArgs(const TestTarget& target, List<String>& ioArgs)
{
    for (const char* const* arg = target.renderTestArgs; *arg; ++arg)
        ioArgs.add(*arg);
}

String getTestTargetDefinition(const TestTarget& target)
{
    StringBuilder definition;
    definition << "-DTARGETS_";
    for (const char* c = target.label; *c; ++c)
        definition.appendChar(CharUtil::toUpper(*c));
    return definition.produceString();
}

// Returns the bit of the target that has the label `label`, or 0 if there is none.
static TestTargetFlags findTargetFlag(const UnownedStringSlice& label)
{
    for (const auto& target : kTestTargets)
    {
        if (label == target.label)
            return target.flag;
    }
    return 0;
}

static String getValidNames()
{
    StringBuilder names;
    names << "all, none";
    for (const auto& target : kTestTargets)
        names << ", " << target.label;
    return names.produceString();
}

SlangResult parseTestTargets(
    const UnownedStringSlice& value,
    TestTargetFlags& outTargets,
    String& outError)
{
    outTargets = 0;
    const UnownedStringSlice name = value.trim();

    // `none` selects no target, and the empty set is the result that the caller expects for it.
    if (name == "none")
        return SLANG_OK;

    if (name == "all")
    {
        outTargets = TestTargetFlag::AllOf;
        return SLANG_OK;
    }

    // Any other value must be the label of one target.
    const TestTargetFlags flag = findTargetFlag(name);
    if (flag == 0)
    {
        StringBuilder error;
        error << "unknown target '" << name << "'. Valid names are: " << getValidNames();
        outError = error.produceString();
        return SLANG_E_INVALID_ARG;
    }

    outTargets = flag;
    return SLANG_OK;
}

} // namespace Slang
