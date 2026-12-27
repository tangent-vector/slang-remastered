#include "slang-test/test-target-util.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

// Returns the labels of the targets in `targets`, joined with a space.
static String labelsOf(TestTargetFlags targets)
{
    StringBuilder labels;
    for (Index i = 0; i < getTestTargetCount(); ++i)
    {
        const TestTarget& target = getTestTargetAt(i);
        if (!(targets & target.flag))
            continue;
        if (labels.getLength() != 0)
            labels << " ";
        labels << target.label;
    }
    return labels.produceString();
}

// Parses `value` and returns the labels of the targets, joined with a space.
static String expandLabels(const char* value)
{
    TestTargetFlags targets = 0;
    String error;
    SLANG_CHECK(SLANG_SUCCEEDED(parseTestTargets(UnownedStringSlice(value), targets, error)));
    return labelsOf(targets);
}

// Returns the error text for a `value` that must not parse.
static String parseError(const char* value)
{
    TestTargetFlags targets = 0;
    String error;
    SLANG_CHECK(SLANG_FAILED(parseTestTargets(UnownedStringSlice(value), targets, error)));
    SLANG_CHECK(targets == 0);
    return error;
}

SLANG_UNIT_TEST(slangTestTargetListParsing, NoRenderApi)
{
    // `all` has every target.
    SLANG_CHECK(expandLabels("all") == "vk");

    // The bits of the targets are the bits of `all`, and a target is one bit.
    TestTargetFlags all = 0;
    for (Index i = 0; i < getTestTargetCount(); ++i)
    {
        const TestTarget& target = getTestTargetAt(i);
        SLANG_CHECK((target.flag & (target.flag - 1)) == 0);
        SLANG_CHECK((all & target.flag) == 0);
        all |= target.flag;
    }
    SLANG_CHECK(all == TestTargetFlag::AllOf);

    // A label selects its target, and the value ignores white space around the label.
    SLANG_CHECK(expandLabels("vk") == "vk");
    SLANG_CHECK(expandLabels(" vk ") == "vk");

    // `none` selects no target. It is a valid result, and it has no bit.
    TestTargetFlags none = TestTargetFlag::AllOf;
    String noneError;
    SLANG_CHECK(SLANG_SUCCEEDED(parseTestTargets(UnownedStringSlice("none"), none, noneError)));
    SLANG_CHECK(none == 0);
    SLANG_CHECK(SLANG_SUCCEEDED(parseTestTargets(UnownedStringSlice(" none "), none, noneError)));
    SLANG_CHECK(none == 0);

    SLANG_CHECK(getTestTarget(TestTargetFlag::Vk).api == RenderApiType::Vulkan);
}

SLANG_UNIT_TEST(slangTestTargetListErrors, NoRenderApi)
{
    // A wrong name is an error, and the text names it. A silent skip would leave out a test that
    // the author wants.
    SLANG_CHECK(parseError("vkk").indexOf("'vkk'") >= 0);

    // The value is one name, so a list of names in any form is an unknown name.
    SLANG_CHECK(parseError("vk+vk").indexOf("'vk+vk'") >= 0);
    SLANG_CHECK(parseError("all-vk").indexOf("'all-vk'") >= 0);
    SLANG_CHECK(parseError("vk,all").indexOf("'vk,all'") >= 0);
    SLANG_CHECK(parseError("none+vk").indexOf("'none+vk'") >= 0);

    // The text lists the valid names.
    SLANG_CHECK(parseError("vkk").indexOf("all, none, vk") >= 0);

    // An empty value is an error.
    SLANG_CHECK(parseError("").indexOf("''") >= 0);
}

SLANG_UNIT_TEST(slangTestTargetLabels, NoRenderApi)
{
    // A comma would split the label, because it separates the options of a test line. Every label
    // has none.
    SLANG_CHECK(getTestTargetCount() > 0);
    for (Index i = 0; i < getTestTargetCount(); ++i)
    {
        const UnownedStringSlice label(getTestTargetAt(i).label);
        SLANG_CHECK(label.indexOf(',') < 0);
    }
}

SLANG_UNIT_TEST(slangTestTargetArgs, NoRenderApi)
{
    // `vk` names its path of the compiler, so the default path of the suite does not change it.
    List<String> args;
    appendTestTargetArgs(getTestTarget(TestTargetFlag::Vk), args);
    SLANG_CHECK_ABORT(args.getCount() == 2);
    SLANG_CHECK(args[0] == "-vk");
    SLANG_CHECK(args[1] == "-emit-spirv-directly");
}

SLANG_UNIT_TEST(slangTestTargetDefinition, NoRenderApi)
{
    // The macro name is `TARGETS_` and the label in capital letters.
    SLANG_CHECK(getTestTargetDefinition(getTestTarget(TestTargetFlag::Vk)) == "-DTARGETS_VK");

    // Every target gives a valid macro name.
    for (Index i = 0; i < getTestTargetCount(); ++i)
    {
        const String definition = getTestTargetDefinition(getTestTargetAt(i));
        SLANG_CHECK(definition.startsWith("-DTARGETS_"));
        for (const char c : definition.getUnownedSlice().tail(2))
            SLANG_CHECK(c == '_' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'));
    }
}

SLANG_UNIT_TEST(slangTestTargetsSupportedCommands, NoRenderApi)
{
    SLANG_CHECK(isTargetsOptionSupportedByCommand(UnownedStringSlice("COMPARE_COMPUTE")));
    SLANG_CHECK(isTargetsOptionSupportedByCommand(UnownedStringSlice("COMPARE_COMPUTE_EX")));
    SLANG_CHECK(isTargetsOptionSupportedByCommand(UnownedStringSlice("COMPARE_RENDER_COMPUTE")));
    SLANG_CHECK(!isTargetsOptionSupportedByCommand(UnownedStringSlice("SIMPLE")));
    SLANG_CHECK(!isTargetsOptionSupportedByCommand(UnownedStringSlice("COMPILE")));
}
