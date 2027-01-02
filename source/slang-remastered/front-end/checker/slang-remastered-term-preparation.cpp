// slang-remastered-term-preparation.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

//
// # Preparing Terms
//
// This file implements the first of the two steps in which the checker reads a term.
// The grammar has one syntax for expressions and for types, and the checker reads a
// term of that syntax in one way, wherever the term stands: in a function body, in an
// initial value, or where a declaration states a type.
//
// What a term means can depend on where it stands: the literal `1` is an `Int` where
// nothing asks for another type and a `Float` where a `Float` is expected, a call of
// `+` on two literals has the type that is expected of it, and `(A, B)` is a tuple
// type where a type is expected and a tuple of two values anywhere else. We therefore
// check a term in two steps, as a bidirectional type checker does:
//
// - `prepareTerm` looks at the term alone. The result is a *prepared term*. Most terms
//   have their classifier whatever is expected of them, and the prepared term then
//   wraps the checked term. Three forms wait for the classifier that is expected of the
//   term: a literal without a suffix, a tuple, and a pending call. An overload set
//   waits for a call, whatever is expected of it.
// - `checkPreparedTerm`, in `slang-remastered-term-checking.cpp`, finishes a prepared
//   term against the *classifier* that is expected of it: the type that is expected of
//   a proper value, or the kind that is expected of a type or of an interface.
//   `settleTerm`, in the same file, finishes a prepared term of which no classifier is
//   expected. Either gives a checked term.
//
// A *checked term* is an expression of the HIR that records its classifier. A *proper
// value* is a checked term whose classifier is a proper type. A term that denotes a
// type, an interface, a module or a generic declaration is a checked term as every
// other one is: a `ValueExpr` that holds the value which the term denotes, and that has
// the classifier of that value, which is a kind, the type of modules, or the classifier
// of the generic declaration. An *error term* is a checked term whose classifier is the
// error value, and stands for a term with a mistake that a diagnostic has reported. A
// term that denotes a place records the accesses that the place allows, and a use of
// the place as a value is a read of it, which `readIfPlace` makes explicit as a `Read`
// node.
//
// The file holds the rule that prepares each form of term, and the code that resolves a
// call. It also holds the parts of the second step that belong to one form of term: the
// settling of a tuple and of a pending call, and the expression of a literal at its
// type.
//
// Where the checker has to know whether a term checks against a classifier before it
// can say what the code means, it checks the term in a *universe* of its own, which
// holds what the check reports until the checker commits or discards it:
// `tryCheckPreparedTerm` does that. The rules of a check are therefore stated once, in
// the functions that check.
//
// A call chooses among the functions that its callee term names, each of which is a
// *candidate*. For a value `a` whose type is a generic type parameter, the callee term
// `a.m` names the functions with the name `m` that the interface of the constraint of
// the type parameter requires, each as a reference through the witness parameter of
// the constraint. For a value whose type is an associated type through a witness, it
// names the functions that the interface of a base of the associated type requires,
// each as a reference through the conformance requirement of that base.
//
// - A candidate is *applicable* when each argument that the call states can be passed
//   to a parameter of the candidate, and the call can leave out the argument of every
//   other parameter of the candidate, which a parameter with a default value allows. A
//   generic function that the callee term leaves partially specialized, because the
//   term states a generic argument for fewer declared parameters than the function has,
//   is applicable when three things hold. `inferGenericArguments` infers a generic
//   argument for each of the other declared parameters from the arguments of the call,
//   and from the type that is expected of the call when one is known. The function at
//   the stated and the inferred generic arguments takes the arguments of the call in
//   the way that the first sentence describes. Each constraint of the function holds
//   for those generic arguments. The callee of such a candidate states a witness for
//   each constraint, which `specializeGenericAtArguments` finds.
// - When exactly one candidate is applicable, the call calls it, unless the last item
//   of this list applies.
// - Among several applicable candidates, one is *better* than another when it is less
//   general: `f(a: Int)` is better than `f<T>(a: T)`. The checker drops each
//   candidate that another is better than, and when exactly one candidate is left,
//   the call calls it, with the same exception.
// - Several candidates that are left make the call a pending call, and the type that
//   is expected of the call chooses among them. Without such a type, the call calls
//   the one candidate whose parameters have the default types of the arguments.
// - One candidate that is left also makes the call a pending call when only the default
//   types of the arguments decide one of its generic arguments, as they decide the `T`
//   of `f<T>(a: T)` for the call `f(1)`. The type that is expected of the call then
//   decides that generic argument in their place, when it can.
//
// A function that a type declares without `static` is called on an instance. The
// callee term of a call can give the call such an *instance*: the base of a member
// term, or the instance of the body for a name alone. The instance is not among the
// arguments, and takes no part in the choice of the callee. `buildCall` passes it to
// the callee that the call has chosen, before the arguments, and passes the default
// value of each parameter whose argument the call leaves out, after them.
//
// A function reads the instance on which it is called, unless it states the attribute
// `[mutating]`: such a function changes the instance where it is, as it would change
// the argument of an `inout` parameter. The function type of a function says which of
// the two the function does, in the passing mode of the parameter that stands for the
// instance. A callee term cannot tell which its call will need, so it gives the
// instance as an `InstanceOfCall`, which keeps a place as a place, and
// `passInstanceOfCall` reads the place or passes it on for the callee that the call has
// chosen.
//
// A call of a function that throws can end with a thrown error in place of a result.
// The language requires a `try` term before such a call, which shows a reader that
// the code after the call may not run. The `try` term takes no part in the choice of
// the callee, so `prepareCallTerm` and `resolveCall` pass the term along, a pending
// call holds it, and `buildCall` looks at it once the callee is known: it requires
// the term exactly for a callee that throws. `checkDestinationOfThrownError` then
// requires that the thrown error has somewhere to go: a `catch` clause of a
// `do`-`catch` statement whose `do` statement holds the call, or the caller of the
// callable that holds the call, when the error type of that callable is the type of
// the thrown error.
//
// An operator other than `&&` and `||` is a function whose name is the operator, so an
// application of such an operator is a call of the functions that a lookup of the
// operator finds. `&&` and `||` do not always evaluate their second operand, so an
// application of one of them is a conditional, as a term of the form `c ? a : b` is:
// an expression that computes one of two values of one type.
//
// A *subscript term* is a term of the form `base[arguments]`. When its base is a type,
// the term denotes an array type. When its base is a value or a place of an array type,
// the term denotes an element of the array, which is a part of the array as a field is
// a part of an instance. The language lets a type declare subscripts, which a subscript
// term then calls. The checker does not handle those declarations yet, so
// `prepareSubscriptTerm` gives a subscript term whose base is an array its meaning
// itself, and the core module declares no subscript for the struct `Array`. A call
// whose callee is an array type creates an array from the values of its elements, and
// `prepareCallOfArrayType` gives that call its meaning in the same way, without a
// constructor of the struct.
//
// Two types are the same type exactly when they are the same value, because the
// value table holds one value for each type.
//

namespace SlangRemastered
{

/// Is `character` one of the characters from `first` to `last`, in the order of their
/// codes?
///
static bool isCharacterInRange(char character, char first, char last)
{
    // The range begins at `first`, and ends at `last`.
    //
    if (character < first)
        return false;
    return character <= last;
}

/// Get the value of `character` as a digit of a number with the radix `radix`, or
/// `radix` itself, which is the value of no digit, when the character is no such digit.
///
static uint64_t getValueOfDigit(char character, uint64_t radix)
{
    uint64_t digit = radix;
    if (isCharacterInRange(character, '0', '9'))
        digit = uint64_t(character - '0');
    else if (isCharacterInRange(character, 'a', 'f'))
        digit = uint64_t(character - 'a') + 10;
    else if (isCharacterInRange(character, 'A', 'F'))
        digit = uint64_t(character - 'A') + 10;
    return digit < radix ? digit : radix;
}

/// Get the radix that the specifier at the start of `spelling`, the spelling of a
/// numeric literal, states: 16 for `0x` and 2 for `0b`, with the letter in either case.
/// Returns 10 for a spelling that begins with no specifier.
///
static uint64_t getRadixOfSpecifier(UnownedStringSlice spelling)
{
    // A specifier has two characters, the first of which is `0`, and at least one more
    // character follows it.
    //
    if (spelling.getLength() <= 2)
        return 10;
    if (spelling[0] != '0')
        return 10;
    switch (spelling[1])
    {
    case 'x':
    case 'X':
        return 16;
    case 'b':
    case 'B':
        return 2;
    default:
        return 10;
    }
}

bool parseIntegerLiteral(UnownedStringSlice spelling, uint64_t& outValue)
{
    // A literal that begins with `0x` or `0b` is hexadecimal or binary, and any other
    // literal is decimal. The digits of a hexadecimal or binary literal follow the two
    // characters of its specifier.
    //
    const uint64_t radix = getRadixOfSpecifier(spelling);
    Index digitOffset = 0;
    if (radix != 10)
        digitOffset = 2;

    uint64_t value = 0;
    for (Index i = digitOffset; i < spelling.getLength(); i++)
    {
        // An underscore among the digits separates digits, and adds nothing.
        //
        const char character = spelling[i];
        if (character == '_')
            continue;

        // A character that is no digit of the radix begins the suffix of the literal.
        //
        const uint64_t digit = getValueOfDigit(character, radix);
        if (digit == radix)
            return false;

        // The value so far, with one more digit, must still fit 64 bits.
        //
        if (value > (~uint64_t(0) - digit) / radix)
            return false;
        value = value * radix + digit;
    }
    outValue = value;
    return true;
}

namespace
{

/// Parse the spelling `spelling` of a decimal floating-point literal that is not
/// malformed.
///
/// Returns `false` when the literal has a suffix, or is not decimal. A literal that is
/// too large for a `double` gives an infinity.
///
bool parseFloatingPointLiteral(UnownedStringSlice spelling, double& outValue)
{
    // `strtod` reads a number from a string that ends with a null character, and knows
    // no digit separator, so it gets a copy of the spelling without the separators.
    //
    StringBuilder digits;
    for (Index i = 0; i < spelling.getLength(); i++)
    {
        if (spelling[i] != '_')
            digits.appendChar(spelling[i]);
    }

    // `strtod` reads a hexadecimal literal, which we do not take.
    //
    if (getRadixOfSpecifier(digits.getUnownedSlice()) == 16)
        return false;

    char* end = nullptr;
    const double value = strtod(digits.getBuffer(), &end);
    if (end != digits.getBuffer() + digits.getLength())
        return false;
    outValue = value;
    return true;
}

/// What keeps the checker from reading a numeric literal that is not malformed.
///
enum class ObstacleToReadingLiteral
{
    /// Nothing does: the checker has read the literal.
    ///
    None,

    /// The suffix of the literal is no suffix of the language.
    ///
    InvalidSuffix,

    /// The literal is an integer literal, and none of the types that its suffix allows
    /// holds the integer that it states.
    ///
    IntegerFitsNoType,

    /// The literal is a hexadecimal floating-point literal. The language has such
    /// literals, and the checker does not read them yet.
    ///
    HexadecimalFloatingPoint,
};

/// Is `character` a digit of a number with the radix `radix`, or the separator `_`,
/// which can stand among the digits of a literal?
///
bool isDigitOrSeparator(char character, uint64_t radix)
{
    if (character == '_')
        return true;
    return getValueOfDigit(character, radix) != radix;
}

/// Get the number of characters of `spelling`, the spelling of an integer literal that
/// is not malformed, that stand before its suffix: the specifier of its radix, when it
/// has one, and its digits with the separators among them.
///
/// The scanner takes any identifier that follows the digits as the suffix, so the
/// suffix begins with the first character that is neither a digit of the radix nor a
/// separator.
///
Index getLengthOfIntegerLiteralBeforeSuffix(UnownedStringSlice spelling)
{
    const uint64_t radix = getRadixOfSpecifier(spelling);
    Index length = 0;
    if (radix != 10)
        length = 2;
    while (length < spelling.getLength())
    {
        if (!isDigitOrSeparator(spelling[length], radix))
            break;
        length++;
    }
    return length;
}

/// The width that the suffix of an integer literal states.
///
enum class WidthOfIntegerSuffix : uint8_t
{
    /// The suffix states no width.
    ///
    None,

    /// The suffix holds one letter `l`, which stands for the width of the type `long`
    /// in the legacy language. That width is the width of `Int`, so the letter changes
    /// no type: a literal with it has the types of a literal whose suffix states no
    /// width. The enumerator is apart from `None` so that a suffix states a width once
    /// at most, and `1lz` is no suffix.
    ///
    Long,

    /// The suffix states the width with two letters `l`.
    ///
    LongLong,

    /// The suffix states the width of a pointer, with the letter `z`.
    ///
    Pointer,
};

/// What the suffix of an integer literal states.
///
struct SuffixOfIntegerLiteral
{
    /// Does the suffix state that the integer is unsigned, with the letter `u`?
    ///
    bool isUnsigned = false;

    /// The width that the suffix states.
    ///
    WidthOfIntegerSuffix width = WidthOfIntegerSuffix::None;
};

/// Is the character of `text` at `index` the character `character`? The answer is no
/// when `index` is at the end of `text` or past it.
///
bool isCharacterAt(UnownedStringSlice text, Index index, char character)
{
    if (index >= text.getLength())
        return false;
    return text[index] == character;
}

/// Read `letters`, the suffix of an integer literal. An empty `letters` is the suffix
/// of a literal without one.
///
/// Returns true, and sets `outSuffix`, when the letters are a suffix of the language:
/// at most one letter `u`, and at most one statement of a width, in either order.
/// Otherwise returns false and leaves `outSuffix` as it is.
///
bool tryReadSuffixOfIntegerLiteral(UnownedStringSlice letters, SuffixOfIntegerLiteral& outSuffix)
{
    SuffixOfIntegerLiteral suffix;
    Index index = 0;
    while (index < letters.getLength())
    {
        const char letter = letters[index];
        index++;
        switch (letter)
        {
        // A suffix states at most once that the integer is unsigned.
        //
        case 'u':
        case 'U':
            if (suffix.isUnsigned)
                return false;
            suffix.isUnsigned = true;
            break;

        // A suffix states at most one width. Two letters `l` of the same case, one
        // after the other, state one width together.
        //
        case 'l':
        case 'L':
            if (suffix.width != WidthOfIntegerSuffix::None)
                return false;
            suffix.width = WidthOfIntegerSuffix::Long;
            if (isCharacterAt(letters, index, letter))
            {
                suffix.width = WidthOfIntegerSuffix::LongLong;
                index++;
            }
            break;

        case 'z':
        case 'Z':
            if (suffix.width != WidthOfIntegerSuffix::None)
                return false;
            suffix.width = WidthOfIntegerSuffix::Pointer;
            break;

        // No other character stands in a suffix of the language.
        //
        default:
            return false;
        }
    }
    outSuffix = suffix;
    return true;
}

/// Get the types among which an integer literal with the suffix `suffix` takes its
/// type: the literal has the first of them that holds its integer on every target.
/// `isDecimal` tells whether the literal is decimal.
///
/// The types are those that the legacy language gives such a literal. A literal that is
/// not unsigned and whose suffix states no width, or the one letter `l`, is an `Int`
/// when that type holds it, and such a literal that is not decimal can be a `UInt`
/// before it is an integer of 64 bits.
///
ConstArrayView<CoreType> getTypesOfIntegerLiteralWithSuffix(
    const SuffixOfIntegerLiteral& suffix,
    bool isDecimal)
{
    static const CoreType kTypesOfSignedDecimal[] = {
        CoreType::Int,
        CoreType::Int64,
        CoreType::UInt64};
    static const CoreType kTypesOfSignedOfOtherRadix[] =
        {CoreType::Int, CoreType::UInt, CoreType::Int64, CoreType::UInt64};
    static const CoreType kTypesOfUnsigned[] = {CoreType::UInt, CoreType::UInt64};
    static const CoreType kTypesOfSignedLongLong[] = {CoreType::Int64, CoreType::UInt64};
    static const CoreType kTypesOfUnsignedLongLong[] = {CoreType::UInt64};
    static const CoreType kTypesOfSignedPointer[] = {CoreType::IntPtr};
    static const CoreType kTypesOfUnsignedPointer[] = {CoreType::UIntPtr};

    switch (suffix.width)
    {
    case WidthOfIntegerSuffix::None:
    case WidthOfIntegerSuffix::Long:
        if (suffix.isUnsigned)
            return makeConstArrayView(kTypesOfUnsigned);
        if (isDecimal)
            return makeConstArrayView(kTypesOfSignedDecimal);
        return makeConstArrayView(kTypesOfSignedOfOtherRadix);

    case WidthOfIntegerSuffix::LongLong:
        if (suffix.isUnsigned)
            return makeConstArrayView(kTypesOfUnsignedLongLong);
        return makeConstArrayView(kTypesOfSignedLongLong);

    case WidthOfIntegerSuffix::Pointer:
        if (suffix.isUnsigned)
            return makeConstArrayView(kTypesOfUnsignedPointer);
        return makeConstArrayView(kTypesOfSignedPointer);
    }
    SLANG_UNREACHABLE("a width that no suffix of an integer literal states");
}

/// An integer literal, as the checker reads its spelling.
///
struct IntegerLiteral
{
    /// The integer that the literal states.
    ///
    uint64_t value = 0;

    /// The scalar core type that the literal has: its type, for a literal with a
    /// suffix, and otherwise its default type, which it has when no other type is
    /// expected of it.
    ///
    CoreType coreType = CoreType::Int;

    /// Does the literal have a suffix? A literal with a suffix has the type `coreType`
    /// whatever is expected of it, also where the suffix changes no type, as `l` does.
    ///
    bool hasSuffix = false;
};

/// Read `spelling`, the spelling of an integer literal that is not malformed.
///
/// Returns `ObstacleToReadingLiteral::None`, and sets `outLiteral`, for a literal whose
/// suffix, when it has one, is a suffix of the language, and whose integer one of the
/// types of `getTypesOfIntegerLiteralWithSuffix` holds. Otherwise returns what keeps
/// the checker from reading the literal, and leaves `outLiteral` as it is.
///
ObstacleToReadingLiteral readIntegerLiteral(UnownedStringSlice spelling, IntegerLiteral& outLiteral)
{
    const Index lengthBeforeSuffix = getLengthOfIntegerLiteralBeforeSuffix(spelling);
    const UnownedStringSlice digits = spelling.head(lengthBeforeSuffix);
    SuffixOfIntegerLiteral suffix;
    if (!tryReadSuffixOfIntegerLiteral(spelling.tail(lengthBeforeSuffix), suffix))
        return ObstacleToReadingLiteral::InvalidSuffix;

    // Each character of `digits` after the specifier is a digit of the radix or a
    // separator, so the parse fails only for an integer that 64 bits do not hold, and
    // no type holds such an integer.
    //
    IntegerLiteral literal;
    literal.hasSuffix = lengthBeforeSuffix != spelling.getLength();
    if (!parseIntegerLiteral(digits, literal.value))
        return ObstacleToReadingLiteral::IntegerFitsNoType;

    // The literal has the first type, among those of its suffix, that holds its
    // integer.
    //
    const bool isDecimal = getRadixOfSpecifier(digits) == 10;
    for (const CoreType coreType : getTypesOfIntegerLiteralWithSuffix(suffix, isDecimal))
    {
        if (literal.value > getLargestIntegerOfScalarCoreType(coreType))
            continue;
        literal.coreType = coreType;
        outLiteral = literal;
        return ObstacleToReadingLiteral::None;
    }
    return ObstacleToReadingLiteral::IntegerFitsNoType;
}

/// Is `character` a letter of the Latin alphabet, in either case?
///
bool isLetter(char character)
{
    if (isCharacterInRange(character, 'a', 'z'))
        return true;
    return isCharacterInRange(character, 'A', 'Z');
}

/// Get the index of the first letter of `text` at the index `start` or after it, or the
/// length of `text` when no letter stands there. `start` is at most that length.
///
Index getIndexOfFirstLetterFrom(UnownedStringSlice text, Index start)
{
    Index index = start;
    while (index < text.getLength())
    {
        if (isLetter(text[index]))
            break;
        index++;
    }
    return index;
}

/// Does the letter that marks the exponent of a decimal literal, an `e` in either case,
/// stand at `index` in `text`? The answer is no when `index` is at the end of `text`.
///
bool isMarkOfExponentAt(UnownedStringSlice text, Index index)
{
    if (isCharacterAt(text, index, 'e'))
        return true;
    return isCharacterAt(text, index, 'E');
}

/// Get the number of characters of `spelling`, the spelling of a decimal floating-point
/// literal that is not malformed, that stand before its suffix: its digits, with the
/// point and the separators among them, and its exponent, when it has one.
///
Index getLengthOfDecimalFloatingPointLiteralBeforeSuffix(UnownedStringSlice spelling)
{
    // The digits, the separators, and the point are no letters, so the first letter of
    // the literal begins its exponent or its suffix. The scanner takes an `e` that
    // follows the digits as the start of an exponent, so only another letter begins the
    // suffix there.
    //
    const Index indexOfFirstLetter = getIndexOfFirstLetterFrom(spelling, 0);
    if (!isMarkOfExponentAt(spelling, indexOfFirstLetter))
        return indexOfFirstLetter;

    // The sign and the digits of the exponent are no letters either, so the next letter
    // begins the suffix.
    //
    return getIndexOfFirstLetterFrom(spelling, indexOfFirstLetter + 1);
}

/// Read `letters`, the suffix of a floating-point literal, which states a scalar core
/// type. `letters` is not empty.
///
/// Returns true, and sets `outCoreType`, when the letters are a suffix of the language.
/// The suffixes are those of the legacy language: `f` states `Float32`, each of `h`,
/// `hf` and `fh` states `Float16`, and each of `l`, `lf` and `fl` states `Float64`, in
/// either case of the letters. Otherwise returns false and leaves `outCoreType` as it
/// is.
///
bool tryReadSuffixOfFloatingPointLiteral(UnownedStringSlice letters, CoreType& outCoreType)
{
    // A suffix has one or two letters. The letter `f` alone states `Float32`, and a
    // suffix with the letter `h` or `l` states the type of that letter, alone or beside
    // one letter `f`.
    //
    SLANG_ASSERT(letters.getLength() != 0);
    bool hasLetterF = false;
    bool hasLetterOfOtherType = false;
    CoreType coreType = CoreType::Float32;
    for (const char letter : letters)
    {
        switch (letter)
        {
        case 'f':
        case 'F':
            if (hasLetterF)
                return false;
            hasLetterF = true;
            break;

        case 'h':
        case 'H':
            if (hasLetterOfOtherType)
                return false;
            hasLetterOfOtherType = true;
            coreType = CoreType::Float16;
            break;

        case 'l':
        case 'L':
            if (hasLetterOfOtherType)
                return false;
            hasLetterOfOtherType = true;
            coreType = CoreType::Float64;
            break;

        // No other character stands in a suffix of the language.
        //
        default:
            return false;
        }
    }
    outCoreType = coreType;
    return true;
}

/// Get the largest number that is a value of the floating-point scalar core type
/// `coreType`.
///
double getLargestNumberOfFloatingPointCoreType(CoreType coreType)
{
    switch (coreType)
    {
    // The largest finite number of 16 bits is (2 - 2^-10) * 2^15.
    //
    case CoreType::Float16:
        return 65504.0;
    case CoreType::Float32:
        return double(FLT_MAX);
    case CoreType::Float64:
        return DBL_MAX;
    default:
        break;
    }
    SLANG_UNREACHABLE("a core type that is no floating-point type");
}

/// Get the smallest number above zero that is a value of the floating-point scalar core
/// type `coreType`.
///
double getSmallestPositiveNumberOfFloatingPointCoreType(CoreType coreType)
{
    switch (coreType)
    {
    // The smallest such number of 16 bits is two to the power of -24.
    //
    case CoreType::Float16:
        return 5.9604644775390625e-8;
    case CoreType::Float32:
        return double(FLT_TRUE_MIN);
    case CoreType::Float64:
        return DBL_TRUE_MIN;
    default:
        break;
    }
    SLANG_UNREACHABLE("a core type that is no floating-point type");
}

/// Is `number`, the number of a floating-point literal, a number above zero that is
/// closer to zero than every such value of the floating-point scalar core type
/// `coreType`?
///
/// A literal states no sign, so `number` must not be negative.
///
bool isPositiveNumberTooSmallForType(double number, CoreType coreType)
{
    SLANG_ASSERT(number >= 0);

    // Zero is a value of the type.
    //
    if (number == 0)
        return false;
    return number < getSmallestPositiveNumberOfFloatingPointCoreType(coreType);
}

/// A floating-point literal, as the checker reads its spelling.
///
struct FloatingPointLiteral
{
    /// The number that the literal states, which need not be a value of its type.
    ///
    double number = 0;

    /// The scalar core type that the literal has: its type, for a literal with a
    /// suffix, and otherwise its default type, which it has when no other type is
    /// expected of it.
    ///
    CoreType coreType = CoreType::Float32;

    /// Does the literal have a suffix, which states its type?
    ///
    bool hasSuffix = false;

    /// Does the literal state a number above zero that is closer to zero than every
    /// `double` above zero? `number` is zero for such a literal.
    ///
    bool isTooSmallForEveryType = false;
};

/// Do `digits`, the digits of a decimal floating-point literal, state a number above
/// zero? They do when a digit other than `0` stands before the exponent.
///
bool doDigitsStateNumberAboveZero(UnownedStringSlice digits)
{
    for (const char character : digits)
    {
        switch (character)
        {
        // The exponent begins here, and its digits do not say whether the number is
        // zero.
        //
        case 'e':
        case 'E':
            return false;

        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            return true;

        default:
            break;
        }
    }
    return false;
}

/// Read `spelling`, the spelling of a floating-point literal that is not malformed.
///
/// Returns `ObstacleToReadingLiteral::None`, and sets `outLiteral`, for a decimal
/// literal whose suffix, when it has one, is a suffix of the language. Otherwise
/// returns what keeps the checker from reading the literal, and leaves `outLiteral` as
/// it is.
///
ObstacleToReadingLiteral readFloatingPointLiteral(
    UnownedStringSlice spelling,
    FloatingPointLiteral& outLiteral)
{
    // We read no hexadecimal literal yet.
    //
    if (getRadixOfSpecifier(spelling) == 16)
        return ObstacleToReadingLiteral::HexadecimalFloatingPoint;

    FloatingPointLiteral literal;
    const Index lengthBeforeSuffix = getLengthOfDecimalFloatingPointLiteralBeforeSuffix(spelling);
    const UnownedStringSlice digits = spelling.head(lengthBeforeSuffix);
    const UnownedStringSlice letters = spelling.tail(lengthBeforeSuffix);
    if (letters.getLength() != 0)
    {
        literal.hasSuffix = true;
        if (!tryReadSuffixOfFloatingPointLiteral(letters, literal.coreType))
            return ObstacleToReadingLiteral::InvalidSuffix;
    }

    // What stands before the suffix is a decimal literal without a suffix, which the
    // parse reads.
    //
    const bool hasParsedDigits = parseFloatingPointLiteral(digits, literal.number);
    SLANG_RELEASE_ASSERT(hasParsedDigits);

    // The parse gives zero for a number above zero that no `double` above zero is as
    // close to zero as.
    //
    if (literal.number == 0)
        literal.isTooSmallForEveryType = doDigitsStateNumberAboveZero(digits);
    outLiteral = literal;
    return ObstacleToReadingLiteral::None;
}

/// Can the function of `binding` implement the operator of a term of the class
/// `termClass`? It can when its fixity, which `getFixityOfFunction` gives, is the
/// fixity of the operator of such a term.
///
bool doesFixityOfFunctionFit(const DeclBinding* binding, CSTNodeClass termClass)
{
    const OperatorFixity fixity = getFixityOfFunction(binding);
    switch (termClass)
    {
    case CSTNodeClass::PrefixOperatorTerm:
        return fixity == OperatorFixity::Prefix;
    case CSTNodeClass::PostfixOperatorTerm:
        return fixity == OperatorFixity::Postfix;
    default:
        return fixity == OperatorFixity::Infix;
    }
}

/// Is the declaration of `binding` a function or a constructor without generic
/// parameters? A call can call such a function as it stands, where it calls a generic
/// function only at generic arguments.
///
bool isNonGenericFunction(const DeclBinding* binding)
{
    switch (binding->content->contentClass)
    {
    case DeclContentClass::Func:
    case DeclContentClass::Constructor:
        return true;
    default:
        return false;
    }
}

/// Is the declaration of `binding` a function or a constructor with generic
/// parameters?
///
bool isGenericFunction(const DeclBinding* binding)
{
    if (binding->content->contentClass != DeclContentClass::Generic)
        return false;
    switch (getLeafContent(binding)->contentClass)
    {
    case DeclContentClass::Func:
    case DeclContentClass::Constructor:
        return true;
    default:
        return false;
    }
}

/// Is the declaration of `binding` a function or a constructor, with or without generic
/// parameters?
///
bool isFunction(const DeclBinding* binding)
{
    if (isNonGenericFunction(binding))
        return true;
    return isGenericFunction(binding);
}

/// Can a call leave out its argument for `parameter`?
///
bool canCallLeaveOutArgumentOf(const DeclBinding* parameter)
{
    // A call that leaves out an argument passes the default value of the parameter.
    // A default value is not a place, so a call cannot leave out the argument of a
    // parameter that takes a place, even when the parameter states a default value.
    //
    if (!getInitialValueOfVariable(parameter->syntaxNode))
        return false;
    return !doesPassingModeTakePlace(getPassingModeOfParameter(parameter));
}

/// Get the least number of arguments that a call of the function of `binding` passes:
/// the number of the parameters of the function up to the last one whose argument a
/// call cannot leave out.
///
Index getLeastArgumentCountOfCall(const DeclBinding* binding)
{
    // A call leaves out the arguments of the last parameters of a function only, so it
    // passes an argument for each parameter before one whose argument it cannot leave
    // out.
    //
    const auto& parameters = getLeafContent(binding)->parameterScope->bindings;
    for (Index count = parameters.getCount(); count > 0; count--)
    {
        if (!canCallLeaveOutArgumentOf(parameters[count - 1]))
            return count;
    }
    return 0;
}

/// Get the name with which a diagnostic names the function of `function`: the name of
/// the function, or, for a constructor, which has no name of its own, the name of the
/// type that declares it.
///
UnownedStringSlice getNameOfFunctionForReport(const DeclBinding* function)
{
    if (getLeafContent(function)->contentClass != DeclContentClass::Constructor)
        return function->name;
    return function->scope->owner->binding->name;
}

/// Is `term` an application of an operator: an infix term, a prefix operator term or a
/// postfix operator term?
///
bool isOperatorApplication(const CSTTerm* term)
{
    switch (term->nodeClass)
    {
    case CSTNodeClass::InfixTerm:
    case CSTNodeClass::PrefixOperatorTerm:
    case CSTNodeClass::PostfixOperatorTerm:
        return true;
    default:
        return false;
    }
}

/// Is `operatorGroup` the group of `&&` or of `||`?
///
/// Such an operator evaluates its second operand only when the first does not decide
/// the result, so it is no call of a function with the operands as its arguments.
///
bool isGroupOfLogicalOperator(InfixOperatorGroup operatorGroup)
{
    switch (operatorGroup)
    {
    case InfixOperatorGroup::LogicalAnd:
    case InfixOperatorGroup::LogicalOr:
        return true;
    default:
        return false;
    }
}

/// Does `prepared` have a *fixed type*: is it a checked term, whose classifier nothing
/// that is expected of the term can change?
///
/// A term of any other kind takes its type from the type that is expected of it, as a
/// literal does, or has no type. The classifier of a checked term that is no proper
/// value is no type, and the code that uses such a term as a value reports it.
///
bool doesTermHaveFixedType(const PreparedTerm& prepared)
{
    return prepared.kind == PreparedTerm::Kind::Checked;
}

/// Is each declaration of `bindings` overloadable?
///
bool isEveryBindingOverloadable(ConstArrayView<const DeclBinding*> bindings)
{
    for (const DeclBinding* binding : bindings)
    {
        if (!isOverloadable(binding))
            return false;
    }
    return true;
}

/// Do `bindings`, the declarations that one name finds, leave the name ambiguous?
/// Several declarations with one name are the candidates of a call when each of them is
/// overloadable, and leave the name ambiguous otherwise.
///
bool doDeclarationsLeaveNameAmbiguous(ConstArrayView<const DeclBinding*> bindings)
{
    // One declaration is what the name means.
    //
    if (bindings.getCount() <= 1)
        return false;
    return !isEveryBindingOverloadable(bindings);
}

/// Is each declaration of `bindings` a function, generic or not?
///
bool isEveryBindingFunction(ConstArrayView<const DeclBinding*> bindings)
{
    for (const DeclBinding* binding : bindings)
    {
        if (!isFunction(binding))
            return false;
    }
    return true;
}

/// Does the checker judge each requirement of `requirements`, which must be
/// requirements of an interface?
///
bool doesCheckerJudgeEveryRequirement(ConstArrayView<const DeclBinding*> requirements)
{
    for (const DeclBinding* requirement : requirements)
    {
        if (!doesCheckerJudgeRequirement(requirement))
            return false;
    }
    return true;
}

/// Note in `ioObstacle` what `judgment` says has kept the checker from comparing two
/// candidates, when it says so. `judgment` is the judgment of one of the candidates at
/// the parameter types of the other.
///
void noteObstacleToComparison(const JudgmentOfCandidate& judgment, ObstacleToComparison& ioObstacle)
{
    switch (judgment.kind)
    {
    case JudgmentOfCandidate::Kind::BlockedByError:
        ioObstacle.isBlockedByError = true;
        break;

    // One report names what the checker lacks, so the first such judgment gives the
    // report its subject.
    //
    case JudgmentOfCandidate::Kind::NotSupported:
        if (!ioObstacle.unsupportedConstruct)
            ioObstacle.unsupportedConstruct = judgment.unsupportedConstruct;
        break;

    default:
        break;
    }
}

/// Is each function of `functions` called on an instance?
///
bool isEveryFunctionCalledOnInstance(ConstArrayView<const DeclBinding*> functions)
{
    for (const DeclBinding* function : functions)
    {
        if (getInstanceSourceOfCallable(function) != InstanceSource::Receiver)
            return false;
    }
    return true;
}

/// Make the instance that `base`, the settled base of a member term, gives a call whose
/// callee the member term names. `base` must be a proper value.
///
InstanceOfCall makeInstanceOfCallFromBase(BodyNode* base)
{
    SLANG_ASSERT(isProperValue(base));
    InstanceOfCall instance;
    instance.expr = base;
    return instance;
}

/// Does `instance` give a call an instance of the type `type`?
///
bool doesInstanceOfCallHaveType(const InstanceOfCall& instance, const Value* type)
{
    // A call gives no instance when it names its callee through a type or a module, or
    // by a name alone in code without an instance.
    //
    if (!instance.expr)
        return false;
    return instance.expr->classifier == type;
}

/// Does `instance`, which gives a call an instance, denote a place that allows the
/// access `neededAccess`?
///
bool doesInstanceOfCallAllowAccess(const InstanceOfCall& instance, Access::Enum neededAccess)
{
    // A value that is in no place allows no access of a place.
    //
    if (!instance.expr->isPlace)
        return false;
    return (instance.expr->accesses & neededAccess) != 0;
}

/// Get the access that a place must allow for an argument that is passed to a
/// parameter with the passing mode `passingMode`, which must be a mode that takes a
/// place.
///
/// An `out` parameter replaces the value that the place holds, and an `inout` or a
/// `ref` parameter changes it where it is.
///
Access::Enum getAccessThatPassingModeNeeds(PassingMode passingMode)
{
    SLANG_ASSERT(doesPassingModeTakePlace(passingMode));
    return passingMode == PassingMode::Out ? Access::Write : Access::Modify;
}

} // namespace

// ## Body Nodes
//

BodyNode* Checker::createNode(BodyNodeClass nodeClass, const CSTNode* syntaxNode)
{
    BodyNode* node = createInArena<BodyNode>();
    node->nodeClass = nodeClass;
    node->syntaxNode = syntaxNode;
    return node;
}

void Checker::setChildren(BodyNode* node, const List<const BodyNode*>& children)
{
    const Index count = children.getCount();
    if (count == 0)
        return;
    node->children = makeConstArrayView(
        m_compileScope.arena.allocateAndCopyArray(children.getBuffer(), size_t(count)),
        count);
}

void Checker::setChild(BodyNode* node, const BodyNode* child)
{
    node->children = makeConstArrayView(m_compileScope.arena.allocateAndCopyArray(&child, 1), 1);
}

/// Does the code that the checker is checking with `context` have an instance: is it
/// the body of a declaration that works on a value, which `this` denotes there?
///
static bool doesBodyHaveInstance(const CheckContext& context)
{
    // A term outside a body, as the type of a global variable is, has no instance.
    //
    if (!context.body)
        return false;
    return context.body->typeOfThis != nullptr;
}

/// Create the expression that denotes the instance of the body that the checker is
/// checking with `context`, for the term `term`. The body must have an instance.
///
BodyNode* Checker::createThisExpr(const CheckContext& context, const CSTTerm* term)
{
    SLANG_ASSERT(doesBodyHaveInstance(context));
    BodyNode* instance = createNode(BodyNodeClass::ThisExpr, term);
    instance->classifier = context.body->typeOfThis;
    instance->isPlace = true;
    instance->accesses = context.body->accessesOfThis;
    return instance;
}

/// Create the expression that reads the value that `place` holds, for the syntax node
/// `syntaxNode`. `place` must denote a place that allows reading.
///
BodyNode* Checker::createReadOfPlace(const CSTNode* syntaxNode, BodyNode* place)
{
    SLANG_ASSERT(place->isPlace);
    BodyNode* read = createNode(BodyNodeClass::Read, syntaxNode);
    read->classifier = place->classifier;
    setChild(read, place);
    return read;
}

/// Get the instance of the body that the checker is checking with `context`, as the
/// instance of a call whose callee the term `term` names alone. The result gives no
/// instance when `context` has no body context, or the body context of code without an
/// instance.
///
InstanceOfCall Checker::getInstanceOfBodyForCall(const CheckContext& context, const CSTTerm* term)
{
    // Code without an instance gives a call none.
    //
    InstanceOfCall instance;
    if (!doesBodyHaveInstance(context))
        return instance;
    instance.expr = createThisExpr(context, term);
    return instance;
}

BodyNode* Checker::createErrorExpr(const CSTNode* syntaxNode)
{
    BodyNode* node = createNode(BodyNodeClass::ErrorExpr, syntaxNode);
    node->classifier = m_values.getErrorValue();
    return node;
}

BodyNode* Checker::createBoolConstant(const CSTNode* syntaxNode, bool value)
{
    const Value* typeOfBool = getCoreType(CoreType::Bool);
    BodyNode* constant = createNode(BodyNodeClass::ValueExpr, syntaxNode);
    constant->value = m_values.getBoolValue(typeOfBool, value);
    constant->classifier = typeOfBool;
    return constant;
}

const Value* Checker::getCoreType(CoreType coreType)
{
    SLANG_ASSERT(isScalarCoreType(coreType));
    return getCoreDeclaration(coreType);
}

DeclRef<GenericDeclContent> Checker::getArrayStruct()
{
    return cast<GenericDeclContent>(getCoreDeclaration(CoreType::Array));
}

const DeclBinding* Checker::getBindingOfCoreModule()
{
    // The core module is the module that the compile scope holds as such, or the
    // module that the checker checks, while the checker checks the core module itself.
    //
    if (m_compileScope.coreModule)
        return m_compileScope.coreModule;
    return m_moduleBinding;
}

const Value* Checker::getCoreDeclaration(CoreType coreType)
{
    const DeclBinding* coreModule = getBindingOfCoreModule();
    const ConstArrayView<const DeclBinding*> bindings =
        findBindingsWithName(*coreModule->content->memberScope, getNameOfCoreType(coreType));
    SLANG_ASSERT(bindings.getCount() == 1);
    return m_values.getDirectDeclRef(bindings[0]);
}

bool Checker::isDeclarationOfCoreModule(const DeclBinding* binding)
{
    return getBindingOfModuleOfDeclaration(binding) == getBindingOfCoreModule();
}

PreparedTerm Checker::makeCheckedTerm(const CSTTerm* term, BodyNode* expr)
{
    SLANG_ASSERT(expr);
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Checked;
    prepared.syntax = term;
    prepared.expr = expr;
    return prepared;
}

PreparedTerm Checker::makeErrorTerm(const CSTTerm* term)
{
    return makeCheckedTerm(term, createErrorExpr(term));
}

BodyNode* Checker::createValueExpr(
    const CheckContext& context,
    const CSTNode* syntaxNode,
    const Value* value)
{
    SLANG_ASSERT(!isErrorValue(value));
    BodyNode* expr = createNode(BodyNodeClass::ValueExpr, syntaxNode);
    expr->value = value;
    expr->classifier = getClassifierOfValue(context, value);
    return expr;
}

PreparedTerm Checker::makeTermThatDenotesValue(
    const CheckContext& context,
    const CSTTerm* term,
    const Value* value)
{
    return makeCheckedTerm(term, createValueExpr(context, term, value));
}

const Value* Checker::getContainerOfMembersOfBase(const CheckContext& context, const BodyNode* base)
{
    // A proper value has the members of its type.
    //
    if (isProperValue(base))
        return base->classifier;

    // Any other base denotes the container itself.
    //
    return getValueOfTerm(context, base, Rate::Link);
}

bool Checker::isProperValueOfCoreType(const BodyNode* checkedTerm, CoreType coreType)
{
    // A term that is no proper value has no proper type as its classifier, and so none
    // of a core type.
    //
    if (!isProperValue(checkedTerm))
        return false;
    return isTypeOfCoreType(checkedTerm->classifier, coreType);
}

PreparedTerm Checker::makeOverloadSetTerm(
    const CheckContext& context,
    const CSTTerm* term,
    UnownedStringSlice name,
    ConstArrayView<const DeclBinding*> functions,
    const Value* container,
    const InstanceOfCall& instance)
{
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::OverloadSet;
    prepared.syntax = term;
    prepared.name = name;
    prepared.instance = instance;

    // A function is no type alias, so the reference to it is a path.
    //
    for (const DeclBinding* function : functions)
    {
        const Value* reference =
            getReferenceThroughContainerOrFromInside(context, function, container);
        SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
        prepared.candidates.add(makeCandidateWithoutStatedGenericArguments(reference));
    }
    return prepared;
}

const Value* Checker::getReferenceThroughContainerOrFromInside(
    const CheckContext& context,
    const DeclBinding* binding,
    const Value* container)
{
    if (container)
        return getReferenceToMember(context, container, binding);
    return getReferenceFromInside(context, binding);
}

// ## Preparing a Term
//

PreparedTerm Checker::prepareTerm(const CheckContext& context, const CSTTerm* term)
{
    // A term that the source text lacks is an `ErrorTerm`: the class `Term` is
    // abstract, so the tree holds no missing node in the place of a term.
    //
    SLANG_ASSERT(!term->hasFlag(CSTNodeFlag::IsMissing));

    switch (term->nodeClass)
    {
    case CSTNodeClass::NameTerm:
        return prepareNameTerm(context, static_cast<const CSTNameTerm*>(term));

    case CSTNodeClass::KeywordTerm:
        return prepareKeywordTerm(context, static_cast<const CSTKeywordTerm*>(term));

    case CSTNodeClass::LiteralTerm:
        return prepareLiteralTerm(context, static_cast<const CSTLiteralTerm*>(term));

    case CSTNodeClass::ParenthesizedTerm:
        return prepareTerm(context, static_cast<const CSTParenthesizedTerm*>(term)->term);

    case CSTNodeClass::TupleTerm:
        return prepareTupleTerm(context, static_cast<const CSTTupleTerm*>(term));

    case CSTNodeClass::MemberTerm:
        return prepareMemberTerm(context, static_cast<const CSTMemberTerm*>(term));

    case CSTNodeClass::CallTerm:
        return prepareCallTerm(context, static_cast<const CSTCallTerm*>(term), nullptr);

    case CSTNodeClass::SubscriptTerm:
        return prepareSubscriptTerm(context, static_cast<const CSTSubscriptTerm*>(term));

    case CSTNodeClass::TryTerm:
        return prepareTryTerm(context, static_cast<const CSTTryTerm*>(term));

    // A `throw` term gives no value, and the language lets one stand where a value is
    // needed all the same, as in `c ? a : throw e`. We handle a `throw` term only
    // where it is a statement of its own, which `checkThrow` checks, and report it
    // anywhere else as not supported.
    //
    case CSTNodeClass::ThrowTerm:
        diagnoseNotSupportedYet(
            context,
            "a 'throw' that is not a statement of its own",
            getRangeOfNode(*context.tree, term));
        return makeErrorTerm(term);

    case CSTNodeClass::ConditionalTerm:
        return prepareConditionalTerm(context, static_cast<const CSTConditionalTerm*>(term));

    case CSTNodeClass::InfixTerm:
    case CSTNodeClass::PrefixOperatorTerm:
    case CSTNodeClass::PostfixOperatorTerm:
        return prepareOperatorApplication(context, term, nullptr);

    // A function type term denotes a function type, which is no proper value. A
    // diagnostic has reported a function type with an error.
    //
    case CSTNodeClass::FunctionTypeTerm:
        {
            const Value* funcType = checkAndGetValueOfFunctionTypeTerm(
                context,
                static_cast<const CSTFunctionTypeTerm*>(term));
            if (doesValueHaveError(funcType))
                return makeErrorTerm(term);
            return makeTermThatDenotesValue(context, term, funcType);
        }

    // A passing mode belongs to a parameter, and the code that checks the type of a
    // parameter takes the mode off before it prepares the type. A mode that arrives
    // here stands somewhere else. We report it, and go on with the term that it stands
    // before.
    //
    case CSTNodeClass::PassingModeTerm:
        {
            auto passingModeTerm = static_cast<const CSTPassingModeTerm*>(term);
            diagnose(
                context,
                Diagnostics::PassingModeNotAllowed{
                    .passingMode = getRangeOfToken(*context.tree, passingModeTerm->passingMode)});
            return prepareTerm(context, passingModeTerm->type);
        }

    // The parser has reported an erroneous term.
    //
    case CSTNodeClass::ErrorTerm:
        return makeErrorTerm(term);

    default:
        break;
    }

    // We handle no other form of term yet: a term of a pack, which needs pack
    // parameters, and a lambda.
    //
    diagnoseNotSupportedYet(context, "a term of this form", getRangeOfNode(*context.tree, term));
    return makeErrorTerm(term);
}

/// Prepare the name `term`.
///
PreparedTerm Checker::prepareNameTerm(const CheckContext& context, const CSTNameTerm* term)
{
    const PreparedTerm prepared = prepareNameWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return prepared;
    return applyGenericArguments(context, term, prepared, term->genericArguments);
}

/// Did a diagnostic report the extended type of the extension around the code of
/// `lookup`, so that the lookup could not reach the members of that type?
///
static bool isExtendedTypeOfLookupUnknown(const LookupFromCode& lookup)
{
    // No extension lies around the code.
    //
    if (!lookup.extendedType)
        return false;
    return isErrorValue(lookup.extendedType);
}

/// Find the reference through which the code of `lookup` reaches `item`, an item of its
/// result, as `getReferenceToMember` takes it: the extended type for a member of the
/// extended type. Returns null for a declaration of a scope around the code, which the
/// code reaches through no container.
///
static const Value* findContainerOfLookupItem(const LookupFromCode& lookup, const LookupItem& item)
{
    // The lookup found every other item in a scope around the code.
    //
    if (!item.isMemberOfExtendedType)
        return nullptr;
    return lookup.extendedType;
}

/// Prepare the name of `term`, without the generic arguments that the term states
/// after the name.
///
PreparedTerm Checker::prepareNameWithoutGenericArguments(
    const CheckContext& context,
    const CSTNameTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);

    // Inside a struct, an enum, an interface or an extension, the name `This` denotes a
    // type, and no declaration gives the name that meaning, so the lookup does not find
    // it. The result is the error value for the name inside an extension whose extended
    // type a diagnostic has reported.
    //
    if (const Value* thisType = findTypeThatNameThisDenotes(context, name))
    {
        if (isErrorValue(thisType))
            return makeErrorTerm(term);
        return makeTermThatDenotesValue(context, term, thisType);
    }

    // Inside an interface, a name that no declaration up to the body of the
    // interface has can be a requirement of a base of the interface, which is
    // nearer to the term than a declaration around the interface. The result is the
    // error value when a diagnostic has reported why the name denotes no such
    // requirement.
    //
    if (const Value* requirement = findRequirementOfBaseThatNameDenotes(context, name, range))
    {
        if (isErrorValue(requirement))
            return makeErrorTerm(term);
        return prepareRequirementNamedInsideInterface(context, term, requirement);
    }

    // Every other name gets its meaning from the lookup, which also reaches the members
    // of the extended type for a term inside an extension.
    //
    const LookupFromCode lookup = lookUpNameFromCode(context, context.scope, name);
    const LookupResult& result = lookup.result;

    // A name inside an interface can find a requirement of the interface, as the
    // name of an associated type does in the type of a function of the interface.
    // What the name denotes depends on the type that conforms to the interface, so
    // the reference goes through the self witness of the interface, which stands for
    // the witness that the conforming type conforms to the interface. We build that
    // reference for a name that finds one requirement that the checker judges.
    //
    if (doesLookupResultHoldRequirement(result))
    {
        // Only a call, with its arguments, can choose among several requirements
        // with one name, and we do not check a call of a requirement inside its
        // interface yet.
        //
        const DeclBinding* requirement = result.items[0].binding;
        if (result.kind != LookupResultKind::OneItem)
        {
            diagnoseNotSupportedYet(
                context,
                "a name inside an interface that several members of the interface have",
                range);
            return makeErrorTerm(term);
        }
        if (!doesCheckerJudgeRequirement(requirement))
        {
            diagnoseNotSupportedYet(
                context,
                "a use, inside an interface, of a member of the interface other than an "
                "associated type without a `where` clause",
                range);
            return makeErrorTerm(term);
        }
        const DeclBinding* selfWitnessParam =
            getSelfWitnessParamOfInterface(requirement->scope->owner);
        return prepareRequirementNamedInsideInterface(
            context,
            term,
            m_values.getDynamicMemberRef(
                getReferenceFromInside(context, selfWitnessParam),
                requirement));
    }

    switch (result.kind)
    {
    case LookupResultKind::NotFound:
        // A name that no declaration has could be a member of the type that an
        // extension around the term was meant to extend. A diagnostic has reported the
        // extended type of that extension, and we report nothing about the name.
        //
        if (isExtendedTypeOfLookupUnknown(lookup))
            return makeErrorTerm(term);
        diagnose(context, Diagnostics::UndefinedIdentifier{.name = name, .location = range});
        return makeErrorTerm(term);

    case LookupResultKind::OneItem:
    case LookupResultKind::OverloadSet:
        return prepareNameThatDenotesDeclarations(context, term, lookup);

    case LookupResultKind::Ambiguous:
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return makeErrorTerm(term);
    }
    SLANG_UNREACHABLE("a lookup result has no kind");
}

/// Prepare `term`, a name alone, as a use of the declarations that `lookup` found for
/// the name: one declaration, or several that are each overloadable.
///
/// Returns an error term when `prepareReferenceToBinding` gives one for the one
/// declaration.
///
PreparedTerm Checker::prepareNameThatDenotesDeclarations(
    const CheckContext& context,
    const CSTNameTerm* term,
    const LookupFromCode& lookup)
{
    const List<LookupItem>& items = lookup.result.items;
    SLANG_ASSERT(items.getCount() != 0);

    // One declaration can be of any sort: a variable, a type, a module, or a function,
    // which `prepareReferenceToBinding` makes an overload set of one candidate.
    //
    // A name alone can denote functions that are called on an instance. Inside the body
    // of a member of a type, or of an extension of the type, it can name another member
    // function of that type. A call of such a function works on the instance of the
    // body, so the instance of the body, when the body has one, goes along with an
    // overload set that a name alone denotes. The instance is only offered here. The
    // body of a member of a nested type has an instance of another type than a function
    // of the outer type takes, and `buildCall` tests the type of the instance once the
    // call has chosen its callee.
    //
    if (items.getCount() == 1)
    {
        PreparedTerm prepared = prepareReferenceToBinding(
            context,
            term,
            items[0].binding,
            findContainerOfLookupItem(lookup, items[0]));
        if (prepared.kind == PreparedTerm::Kind::OverloadSet)
            prepared.instance = getInstanceOfBodyForCall(context, term);
        return prepared;
    }

    // Several declarations with one name are the candidates of a call. Each of them is
    // overloadable, and so a function, and a function is no type alias, so the
    // reference to it is a path.
    //
    SLANG_ASSERT(lookup.result.kind == LookupResultKind::OverloadSet);
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::OverloadSet;
    prepared.syntax = term;
    prepared.name = getSpellingOrEmpty(*context.tree, term->name);
    prepared.instance = getInstanceOfBodyForCall(context, term);
    for (const LookupItem& item : items)
    {
        const Value* reference = getReferenceThroughContainerOrFromInside(
            context,
            item.binding,
            findContainerOfLookupItem(lookup, item));
        SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
        prepared.candidates.add(makeCandidateWithoutStatedGenericArguments(reference));
    }
    return prepared;
}

/// Prepare `term`, a name inside an interface that denotes `requirement`: the reference
/// to a requirement of the interface, or of a base of the interface, through a witness
/// of the conforming type of the interface.
///
/// `requirement` must refer to a requirement that a name finds and that the checker
/// judges, which is an associated type or a function. Returns an error term, after a
/// report, for a function.
///
PreparedTerm Checker::prepareRequirementNamedInsideInterface(
    const CheckContext& context,
    const CSTTerm* term,
    const Value* requirement)
{
    // A requirement that is a function is one that code calls, on an instance of the
    // conforming type or without one, and we do not check such a call yet. The
    // reference to a requirement through a witness is a path, whose content is the
    // content of the requirement.
    //
    if (!as<AssociatedTypeDeclContent>(requirement))
    {
        SLANG_ASSERT(as<FuncDeclContent>(requirement));
        reportFunctionOfInterfaceNamedInsideInterface(context, getRangeOfNode(*context.tree, term));
        return makeErrorTerm(term);
    }
    return makeTermThatDenotesValue(context, term, requirement);
}

/// Find the generic declaration that `checkedTerm` denotes without generic arguments:
/// the path that the classifier of the term classifies, when that classifier is the
/// classifier of a generic declaration. Returns a null reference for any other term.
///
static DeclRef<GenericDeclContent> findGenericThatTermDenotes(const BodyNode* checkedTerm)
{
    const ValueRef<GenericClassifier> classifier = as<GenericClassifier>(checkedTerm->classifier);
    if (!classifier)
        return DeclRef<GenericDeclContent>();
    return cast<GenericDeclContent>(getGenericOfGenericClassifier(classifier));
}

/// Prepare `term`, which states the generic arguments of `clause`. `prepared` is the
/// prepared term of `term` without its generic arguments.
///
/// Returns the prepared term of what `prepared` names at the generic arguments, or an
/// error term when there is no such term. The function reports a term, other than an
/// error term, that names neither a generic declaration nor functions, and
/// `specializeGenericAtPreparedArguments` and `specializeOverloadSet` say when each of
/// them reports.
///
PreparedTerm Checker::applyGenericArguments(
    const CheckContext& context,
    const CSTTerm* term,
    const PreparedTerm& prepared,
    const CSTGenericArgumentsClause* clause)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::OverloadSet:
        return specializeOverloadSet(context, term, prepared, clause);

    case PreparedTerm::Kind::Checked:
        {
            // A diagnostic has reported an error term.
            //
            if (isErrorTerm(prepared))
                return prepared;

            // A checked term that denotes a generic declaration names what the
            // declaration wraps, at the arguments. A diagnostic has reported why the
            // declaration has no reference at them when the reference is the error
            // value.
            //
            const DeclRef<GenericDeclContent> generic = findGenericThatTermDenotes(prepared.expr);
            if (!generic)
                break;
            List<PreparedGenericArgument> arguments;
            prepareGenericArguments(context, clause, arguments);
            const Value* reference =
                specializeGenericAtPreparedArguments(context, generic, arguments, range);
            if (isErrorValue(reference))
                return makeErrorTerm(term);
            return makeTermThatDenotesValue(context, term, reference);
        }

    default:
        break;
    }

    // Only a generic declaration takes generic arguments, and a term of any other kind
    // names none. The report says what the term denotes instead.
    //
    StringBuilder found;
    appendDescriptionOfTerm(context, found, prepared);
    diagnose(context, Diagnostics::ExpectedAGeneric{.found = found.produceString(), .expr = range});
    return makeErrorTerm(term);
}

/// Can the generic function of `generic` take `argumentCount` generic arguments that a
/// term states after the name of the function?
///
static bool canGenericFunctionTakeArgumentCount(const DeclBinding* generic, Index argumentCount)
{
    // A call infers the generic arguments that a term leaves out, so a function takes
    // any number of arguments up to the number of the parameters that it declares.
    //
    if (argumentCount <= getDeclaredParamsOfGeneric(generic->content).getCount())
        return true;

    // Only a pack parameter lets a function take more arguments than it declares
    // parameters, and `getFitOfGenericArgumentCount` then says that the count fits.
    //
    return getFitOfGenericArgumentCount(generic, argumentCount) !=
           FitOfGenericArgumentCount::WrongCount;
}

/// Get the overload set that `term` names: the generic functions of `overloadSet` that
/// declare a parameter for each of the generic arguments of `clause`, and whose
/// declared parameters accept those arguments. Each argument is prepared once, and
/// judged against the classifier of the declared parameter that takes it once for each
/// function.
///
/// A function that declares as many parameters as the clause states arguments is in the
/// set at those arguments, when its constraints hold for them. A function that declares
/// more parameters is in the set partially specialized, as the documentation of
/// `CandidateOfCall` defines that: a call infers its other generic arguments, and the
/// code that resolves the call tests its constraints.
///
/// Returns an error term, after a report, in the following cases:
///
/// - No function of the set is generic, or each generic function of the set declares
///   fewer parameters than the clause states arguments.
/// - The checker does not take generic arguments for a function of the set that takes
///   the number of the arguments: one that declares a parameter for each of them, or
///   one that has a pack parameter.
/// - Each function that declares a parameter for each of the arguments has a declared
///   parameter that does not accept its argument. The report is about the first such
///   function.
/// - The checker does not support an argument yet that the language lets a declared
///   parameter of a function accept.
/// - An argument that a declared parameter of a function accepts divides by a constant
///   that is zero.
/// - Each function whose declared parameters accept the arguments declares no more
///   parameters than those, and has a constraint that does not hold for the arguments.
/// - The checker cannot tell whether a constraint of a function holds, because a
///   statement of conformance that it does not read yet could say that it does.
///
/// Returns an error term without a report when a diagnostic has reported what keeps
/// the function from building the set:
///
/// - An argument has an error.
/// - The type of a value parameter of a function has an error, so that the checker
///   cannot tell whether the parameter accepts its argument.
/// - An error keeps the checker from telling whether a constraint of a function holds.
///
PreparedTerm Checker::specializeOverloadSet(
    const CheckContext& context,
    const CSTTerm* term,
    const PreparedTerm& overloadSet,
    const CSTGenericArgumentsClause* clause)
{
    // The grammar lets a term state one generic arguments clause, so the overload set
    // states no generic arguments yet, and each of its generic functions is the
    // reference to a generic declaration.
    //
    for (const CandidateOfCall& candidate : overloadSet.candidates)
        SLANG_ASSERT(candidate.statedGenericArguments.getCount() == 0);

    // The generic arguments choose among the functions before a call does: a function
    // stays a candidate when it is generic and declares a parameter for each of the
    // arguments. The arguments stand for the first declared parameters of the function,
    // in their order, and a call infers the generic arguments of the parameters that
    // the function declares after those.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const Index argumentCount = clause->arguments.getCount();
    List<DeclRef<GenericDeclContent>> candidatesThatFit;
    const DeclBinding* firstGenericOfWrongCount = nullptr;
    for (const CandidateOfCall& candidateOfSet : overloadSet.candidates)
    {
        // A function that is not generic takes no generic arguments.
        //
        const DeclRef<GenericDeclContent> candidate =
            as<GenericDeclContent>(candidateOfSet.reference);
        if (!candidate)
            continue;

        // A function that does not take the number of the arguments is no candidate.
        //
        const DeclBinding* generic = getBindingOfPath(candidate);
        if (!canGenericFunctionTakeArgumentCount(generic, argumentCount))
        {
            if (!firstGenericOfWrongCount)
                firstGenericOfWrongCount = generic;
            continue;
        }

        // A function that takes the number of the arguments can be the one that the
        // language chooses. When the checker takes no generic arguments for it, we
        // therefore refuse the term, even when the checker takes them for another
        // function of the set.
        //
        if (!checkThatCheckerTakesGenericArgumentsFor(context, generic, range))
            return makeErrorTerm(term);
        candidatesThatFit.add(candidate);
    }

    // With no candidate left, we report the count that the first generic function
    // takes, or that no function of the name is generic.
    //
    if (candidatesThatFit.getCount() == 0)
    {
        if (firstGenericOfWrongCount)
        {
            reportWrongCountOfGenericArguments(
                context,
                firstGenericOfWrongCount,
                argumentCount,
                range);
        }
        else
        {
            diagnose(
                context,
                Diagnostics::ExpectedAGeneric{.found = String(overloadSet.name), .expr = range});
        }
        return makeErrorTerm(term);
    }

    List<PreparedGenericArgument> arguments;
    prepareGenericArguments(context, clause, arguments);

    // A function with a declared parameter that does not accept its argument, as a
    // type parameter accepts no value, is no candidate of the term either. A function
    // of which we cannot tell whether its declared parameters accept the arguments
    // could be the one that the language chooses, so we refuse the term: for an
    // argument that divides by zero or that we do not support yet, with that report,
    // and for an argument or a classifier with an error, without a report of our own.
    //
    // The value of an argument belongs to the function whose parameter takes it,
    // because the classifier of the parameter says what the argument is.
    //
    struct CandidateThatAcceptsArguments
    {
        /// The reference to the generic declaration of the function.
        ///
        DeclRef<GenericDeclContent> generic;

        /// The value that each argument has for the function, in the order of the
        /// arguments.
        ///
        List<const Value*> valuesOfArguments;
    };
    List<CandidateThatAcceptsArguments> candidatesThatAcceptArguments;
    const DeclBinding* firstGenericThatDoesNotAccept = nullptr;
    JudgmentOfGenericArguments judgmentOfFirstGenericThatDoesNotAccept;
    for (const DeclRef<GenericDeclContent> candidate : candidatesThatFit)
    {
        const DeclBinding* generic = getBindingOfPath(candidate);
        const JudgmentOfGenericArguments judgment =
            judgeGenericArguments(context, generic, arguments);
        if (judgment.indexOfFirstWithoutValue == -1)
        {
            candidatesThatAcceptArguments.add(
                CandidateThatAcceptsArguments{candidate, judgment.values});
            continue;
        }
        if (!isJudgmentThatParamDoesNotAcceptArgument(judgment.judgmentOfFirstWithoutValue))
        {
            reportFirstGenericArgumentWithoutValue(context, generic, arguments, judgment);
            return makeErrorTerm(term);
        }
        if (!firstGenericThatDoesNotAccept)
        {
            firstGenericThatDoesNotAccept = generic;
            judgmentOfFirstGenericThatDoesNotAccept = judgment;
        }
    }

    // With no candidate left, we report the argument that the first function does not
    // accept, which stands for those of the other functions.
    //
    if (candidatesThatAcceptArguments.getCount() == 0)
    {
        reportFirstGenericArgumentWithoutValue(
            context,
            firstGenericThatDoesNotAccept,
            arguments,
            judgmentOfFirstGenericThatDoesNotAccept);
        return makeErrorTerm(term);
    }

    // A function that declares more parameters than the term states arguments stays
    // partially specialized: the term names its generic declaration, with the values of
    // the arguments beside it. Its constraints can mention a declared parameter that
    // has no generic argument yet, so the code that resolves a call tests them, once it
    // has inferred the other generic arguments.
    //
    // The arguments are all the generic arguments of any other function. Such a
    // function is no candidate of the term when one of its constraints does not hold
    // for them. A function of which we cannot tell whether its constraints hold could
    // be the one that the language chooses, so we refuse the term. An error that keeps
    // us from telling has been reported, and the term then gets no report of its own.
    //
    PreparedTerm specialized = overloadSet;
    specialized.candidates.clear();
    UnmetConstraint firstUnmetConstraint;
    for (const CandidateThatAcceptsArguments& candidateThatAccepts : candidatesThatAcceptArguments)
    {
        const DeclRef<GenericDeclContent> candidate = candidateThatAccepts.generic;
        const List<const Value*>& values = candidateThatAccepts.valuesOfArguments;
        const Index declaredParameterCount =
            getDeclaredParamsOfGeneric(getBindingOfPath(candidate)->content).getCount();
        if (values.getCount() < declaredParameterCount)
        {
            specialized.candidates.add(CandidateOfCall{candidate, values});
            continue;
        }

        const SpecializationOfGeneric specialization = specializeGenericAtArguments(
            context,
            candidate,
            makeConstArrayView(values.getBuffer(), values.getCount()));
        switch (specialization.kind)
        {
        case SpecializationOfGeneric::Kind::Specialized:
            specialized.candidates.add(
                makeCandidateWithoutStatedGenericArguments(specialization.reference));
            break;

        case SpecializationOfGeneric::Kind::LacksWitness:
            if (!firstUnmetConstraint.witnessParam)
                firstUnmetConstraint = specialization.unmetConstraint;
            break;

        case SpecializationOfGeneric::Kind::BlockedByError:
            return makeErrorTerm(term);

        case SpecializationOfGeneric::Kind::NotSupported:
            diagnoseNotSupportedYet(context, specialization.unsupportedConstruct, range);
            return makeErrorTerm(term);
        }
    }

    // With no candidate left, we report the unmet constraint of the first function,
    // which stands for those of the other functions.
    //
    if (specialized.candidates.getCount() == 0)
    {
        reportUnmetConstraint(context, firstUnmetConstraint, range);
        return makeErrorTerm(term);
    }
    return specialized;
}

/// Prepare `term` as a use of the declaration of `binding`, which the term names.
/// `container` is the reference through which the term reaches the declaration, as
/// `getReferenceToMember` takes it, and is null when the lookup of a name found the
/// declaration in a scope around the term.
///
PreparedTerm Checker::prepareReferenceToBinding(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* binding,
    const Value* container)
{
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    if (isContentClassOfVariable(leafClass))
        return prepareVariable(context, term, binding, container);

    // One function is an overload set of one candidate, so that a call treats every
    // function that a name finds in the same way. A generic function is a candidate
    // too: generic arguments after the name make it a function that a call can take,
    // and a call of it without them infers them. The set has no instance here:
    // `prepareNameThatDenotesDeclarations` adds the instance of the body to the set of
    // a name alone.
    //
    if (isFunction(binding))
    {
        return makeOverloadSetTerm(
            context,
            term,
            binding->name,
            makeConstArrayView(&binding, 1),
            container,
            InstanceOfCall());
    }

    // An enum case is a value of its enum, which a reference to the case denotes. A
    // case is no type alias, so the reference to it is a path.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (leafClass == DeclContentClass::EnumCase)
    {
        const Value* reference =
            getReferenceThroughContainerOrFromInside(context, binding, container);
        SLANG_ASSERT(Path::contains(reference));
        return makeTermThatDenotesValue(context, term, reference);
    }

    // A generic value parameter stands for the value that a use of the generic
    // declaration which declares it states as the generic argument, and a reference
    // to the parameter denotes that value. A generic parameter stands in the
    // parameter scope of its generic declaration, which no member of a module or of a
    // type is looked up in, so only a name alone finds it, and its reference is the
    // one from inside the declaration.
    //
    if (leafClass == DeclContentClass::GenericValueParam)
    {
        SLANG_ASSERT(!container);
        return makeTermThatDenotesValue(context, term, getReferenceFromInside(context, binding));
    }

    // A use of a property is a proper value, and we do not build the expression for it
    // yet. Nor do we build one for an entry point that code names. A generic pack
    // parameter stands for several types, and no classifier stands for a pack yet.
    //
    switch (leafClass)
    {
    case DeclContentClass::EntryPoint:
        diagnoseNotSupportedYet(context, "a use of an entry point as a value", range);
        return makeErrorTerm(term);

    case DeclContentClass::Property:
        diagnoseNotSupportedYet(context, "a use of a property as a value", range);
        return makeErrorTerm(term);

    case DeclContentClass::GenericPackParam:
        diagnoseNotSupportedYet(context, "a use of a generic pack parameter", range);
        return makeErrorTerm(term);

    default:
        break;
    }

    // Any other declaration declares a type, an interface, a module or a generic
    // declaration, which the term denotes. The reference to a type alias whose type has
    // an error is the error value, which a diagnostic has reported.
    //
    const Value* reference = getReferenceThroughContainerOrFromInside(context, binding, container);
    if (isErrorValue(reference))
        return makeErrorTerm(term);
    return makeTermThatDenotesValue(context, term, reference);
}

/// Does the code that the checker is checking with `context` have an instance of the
/// nominal type whose declaration declares the field of `field`?
///
static bool doesBodyHaveInstanceOfTypeThatDeclaresField(
    const CheckContext& context,
    const DeclBinding* field)
{
    // Code without an instance has no instance of the type.
    //
    if (!doesBodyHaveInstance(context))
        return false;

    // The instance has the field when its type is the nominal type that declares the
    // field, at the generic arguments that the code of the body sees. The two are the
    // same type exactly when one declaration declares them.
    //
    const DeclBinding* typeThatDeclaresField = field->scope->owner->binding;
    return getBindingOfPath(context.body->typeOfThis) == typeThatDeclaresField;
}

/// Prepare `term` as a use of the variable of `binding`. `container` is the reference
/// to the module or to the type through which the term reaches the variable, and is
/// null when the lookup of a name found the variable in a scope around the term.
///
PreparedTerm Checker::prepareVariable(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* binding,
    const Value* container)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    switch (leafClass)
    {
    // Validation has reported a variable whose keyword and rate state no category.
    //
    case DeclContentClass::ErrorVar:
        return makeErrorTerm(term);

    // The body that declares a local variable holds what the checker knows about it.
    //
    case DeclContentClass::LocalBinding:
        {
            SLANG_ASSERT(context.body);
            const LocalInfo* local = context.body->locals.tryGetValue(binding);
            SLANG_ASSERT(local);
            BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
            expr->value = m_values.getDirectDeclRef(binding);
            expr->classifier = local->type;
            expr->isPlace = true;
            expr->accesses = local->accesses;
            return makeCheckedTerm(term, expr);
        }

    // A field is a part of an instance, and a name alone reaches the field of the
    // instance that `this` denotes. The body has such an instance when it is the body
    // of a member of the type that declares the field, or of a member of an extension
    // of that type.
    //
    case DeclContentClass::Field:
        {
            if (!doesBodyHaveInstanceOfTypeThatDeclaresField(context, binding))
            {
                diagnose(
                    context,
                    Diagnostics::NoInstanceInScope{.name = binding->name, .location = range});
                return makeErrorTerm(term);
            }

            return prepareFieldOfInstance(context, term, binding, createThisExpr(context, term));
        }

    default:
        break;
    }

    // Any other variable is a place by itself, which a reference to its declaration
    // denotes. A variable is no type alias, so the reference to it is a path.
    //
    const Value* reference = getReferenceThroughContainerOrFromInside(context, binding, container);
    SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
    BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
    expr->value = reference;
    expr->classifier = getTypeOfReference(context, reference);
    expr->isPlace = true;
    expr->accesses = getAccessesOfVariable(binding);

    // Every variable but a compile-time constant needs nothing more.
    //
    const PreparedTerm place = makeCheckedTerm(term, expr);
    if (leafClass != DeclContentClass::CompileTimeConstant)
        return place;

    // A constant whose type has an error has been reported already, and gets no second
    // report.
    //
    if (doesValueHaveError(expr->classifier))
        return place;

    // The value of a compile-time constant is its initial value, so code that uses the
    // constant depends on that value as well as on the type of the constant. Asking
    // for it here makes constants that are defined through each other a cycle of
    // facts, which the checker reports.
    //
    // A term that asks for a fact in progress closes a cycle, and the report of the
    // cycle says what is wrong with the term. The term is an error term then, so that
    // the initial value of a constant on the cycle holds an expression with an error.
    // The evaluation of an initial value follows the constants that the value names,
    // and it ends at such an expression.
    //
    const AnalysisResult initializer = requireFact(context.run, Analysis::Initializer, binding);
    if (isResultOfNodeFactInProgress(initializer))
        return makeErrorTerm(term);
    return place;
}

/// Is `instance` the instance that a constructor fills in: the instance of the body
/// that the checker is checking with `context`, when that body is the body of a
/// constructor?
///
static bool isInstanceThatConstructorFillsIn(const CheckContext& context, const BodyNode* instance)
{
    // Only `this` denotes the instance of a body.
    //
    if (instance->nodeClass != BodyNodeClass::ThisExpr)
        return false;
    return context.body->callable->contentClass == DeclContentClass::Constructor;
}

/// Prepare `term` as the field of `field` of the instance that `instance` denotes or
/// computes.
///
PreparedTerm Checker::prepareFieldOfInstance(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* field,
    BodyNode* instance)
{
    // A field of an instance is a part of the instance: a place when the instance is a
    // place, and a value otherwise.
    //
    BodyNode* expr = createNode(BodyNodeClass::Member, term);
    expr->value = getReferenceToMember(context, instance->classifier, field);
    expr->classifier = getTypeOfReference(context, expr->value);
    expr->isPlace = instance->isPlace;
    setChild(expr, instance);
    if (!instance->isPlace)
        return makeCheckedTerm(term, expr);

    // The field allows what its instance allows. A field that the keyword `let`
    // declares allows reading alone, except in the instance that a constructor fills
    // in, where a write is what gives the field its value.
    //
    expr->accesses = instance->accesses;
    if (!isInstanceThatConstructorFillsIn(context, instance))
        expr->accesses &= getAccessesOfVariable(field);
    return makeCheckedTerm(term, expr);
}

/// Prepare the keyword term `term`.
///
PreparedTerm Checker::prepareKeywordTerm(const CheckContext& context, const CSTKeywordTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice keyword = getSpellingOrEmpty(*context.tree, term->keyword);

    if (keyword == UnownedStringSlice("true"))
        return makeCheckedTerm(term, createBoolConstant(term, true));
    if (keyword == UnownedStringSlice("false"))
        return makeCheckedTerm(term, createBoolConstant(term, false));

    if (keyword == UnownedStringSlice("this"))
    {
        // `this` denotes the instance that a member of a type works on, and only the
        // body of such a member has one.
        //
        if (!doesBodyHaveInstance(context))
        {
            diagnose(context, Diagnostics::NoInstanceInScope{.name = keyword, .location = range});
            return makeErrorTerm(term);
        }
        return makeCheckedTerm(term, createThisExpr(context, term));
    }

    // `none` and `nullptr` are values of types that need a generic of the core module.
    //
    StringBuilder construct;
    construct << "the keyword '" << keyword << "' as an expression";
    diagnoseNotSupportedYet(context, construct.produceString(), range);
    return makeErrorTerm(term);
}

/// Prepare the literal `term`.
///
PreparedTerm Checker::prepareLiteralTerm(const CheckContext& context, const CSTLiteralTerm* term)
{
    // The lexer has reported a malformed literal, whose spelling need not have the form
    // of a literal.
    //
    const Token& token = context.tree->tokenList->tokens[term->literal];
    if (token.isMalformed())
        return makeErrorTerm(term);

    // We read the type that the literal has when no other type is expected of it, the
    // number that it states, as a constant of that type, and whether it has a suffix.
    //
    // A `-` before a literal is an operator that applies to the literal, so the number
    // that a literal states is never negative. The smallest value of a signed integer
    // type can therefore not be written as a literal, because its magnitude is no value
    // of the type.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const Value* type = nullptr;
    const Value* constant = nullptr;
    bool hasSuffix = false;
    switch (token.getKind())
    {
    case LexemeKind::IntegerLiteral:
        {
            const UnownedStringSlice spelling = token.getSpelling();
            IntegerLiteral literal;
            switch (readIntegerLiteral(spelling, literal))
            {
            case ObstacleToReadingLiteral::None:
                break;

            case ObstacleToReadingLiteral::InvalidSuffix:
                diagnose(
                    context,
                    Diagnostics::InvalidIntegerLiteralSuffix{
                        .suffix = spelling.tail(getLengthOfIntegerLiteralBeforeSuffix(spelling)),
                        .location = range});
                return makeErrorTerm(term);

            case ObstacleToReadingLiteral::IntegerFitsNoType:
                diagnose(
                    context,
                    Diagnostics::IntegerLiteralFitsNoType{.literal = spelling, .location = range});
                return makeErrorTerm(term);

            // Only a floating-point literal has this form.
            //
            case ObstacleToReadingLiteral::HexadecimalFloatingPoint:
                SLANG_UNREACHABLE("an integer literal with the form of a floating-point one");
            }
            type = getCoreType(literal.coreType);
            constant = m_values.getIntValue(type, int64_t(literal.value));
            hasSuffix = literal.hasSuffix;
            break;
        }

    case LexemeKind::FloatingPointLiteral:
        {
            const UnownedStringSlice spelling = token.getSpelling();
            FloatingPointLiteral literal;
            switch (readFloatingPointLiteral(spelling, literal))
            {
            case ObstacleToReadingLiteral::None:
                break;

            case ObstacleToReadingLiteral::InvalidSuffix:
                diagnose(
                    context,
                    Diagnostics::InvalidFloatingPointLiteralSuffix{
                        .suffix = spelling.tail(
                            getLengthOfDecimalFloatingPointLiteralBeforeSuffix(spelling)),
                        .location = range});
                return makeErrorTerm(term);

            case ObstacleToReadingLiteral::HexadecimalFloatingPoint:
                diagnoseNotSupportedYet(context, "a hexadecimal floating-point literal", range);
                return makeErrorTerm(term);

            // Only an integer literal states an integer.
            //
            case ObstacleToReadingLiteral::IntegerFitsNoType:
                SLANG_UNREACHABLE("a floating-point literal that states an integer");
            }

            // A number that no `double` above zero is as close to zero as is zero at
            // every type that the literal can take, so we report it here, once, for the
            // type that the literal has when no other type is expected of it.
            //
            if (literal.isTooSmallForEveryType)
            {
                diagnose(
                    context,
                    Diagnostics::FloatLiteralTooSmall{
                        .literal = token.getSpelling(),
                        .type = getNameOfCoreType(literal.coreType),
                        .convertedValue = "0",
                        .location = range});
            }

            // A literal with a suffix has its type, so it is the constant of that type
            // for its number. A literal without one takes its type later, and
            // `createExprOfLiteral` then makes that constant, so it holds its number as
            // it states it until then.
            //
            type = getCoreType(literal.coreType);
            hasSuffix = literal.hasSuffix;
            if (hasSuffix)
            {
                constant = getFloatingPointConstantOfLiteral(
                    context,
                    term,
                    literal.number,
                    literal.coreType);
            }
            else
            {
                constant = m_values.getFloatValue(type, literal.number);
            }
            break;
        }

    default:
        diagnoseNotSupportedYet(context, "a literal of this kind", range);
        return makeErrorTerm(term);
    }

    // A literal whose suffix states its type is the constant of that type, whatever
    // type is expected of it, so it is a value and no literal term.
    //
    if (hasSuffix)
    {
        BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
        expr->classifier = type;
        expr->value = constant;
        return makeCheckedTerm(term, expr);
    }

    // A literal without a suffix is held as the constant of its default type, and waits
    // for the type that is expected of it.
    //
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Literal;
    prepared.syntax = term;
    prepared.defaultType = type;
    prepared.value = constant;
    return prepared;
}

/// Prepare the tuple `term`.
///
PreparedTerm Checker::prepareTupleTerm(const CheckContext& context, const CSTTupleTerm* term)
{
    // What a tuple denotes depends on what is expected of it: `(A, B)` is a tuple type
    // where a type is expected, and a value with two elements anywhere else. The
    // prepared term therefore holds the prepared elements, and the function that
    // finishes the term finishes each of them.
    //
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Tuple;
    prepared.syntax = term;
    for (Index i = 0; i < term->elements.getCount(); i++)
        prepared.elements.add(prepareTerm(context, term->elements[i]));
    return prepared;
}

/// Settle `tuple`, a term of the kind `Tuple`, as a value: the tuple of the values of
/// its elements, each of which is settled as a value.
///
BodyNode* Checker::settleTupleAsProperValue(const CheckContext& context, const PreparedTerm& tuple)
{
    SLANG_ASSERT(tuple.kind == PreparedTerm::Kind::Tuple);
    List<const BodyNode*> elements;
    List<const Value*> elementTypes;
    for (const PreparedTerm& preparedElement : tuple.elements)
    {
        BodyNode* element = settleTermAsProperValue(context, preparedElement);
        elements.add(element);
        elementTypes.add(element->classifier);
    }
    BodyNode* expr = createNode(BodyNodeClass::MakeTuple, tuple.syntax);
    expr->classifier = m_values.getTupleType(
        makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
    setChildren(expr, elements);
    return expr;
}

/// Check `tuple`, a term of the kind `Tuple`, as a term that is expected to give a value
/// of the tuple type `tupleType`, which has as many elements as the tuple. Each element
/// of the tuple is checked against the corresponding element type of `tupleType`.
///
/// Returns the expression that computes the tuple. An element that does not give a
/// value of its type is an `ErrorExpr` in it, which a diagnostic has reported, and the
/// type of the expression then has an error.
///
BodyNode* Checker::checkTupleAgainstTupleType(
    const CheckContext& context,
    const PreparedTerm& tuple,
    const Value* tupleType)
{
    SLANG_ASSERT(tuple.kind == PreparedTerm::Kind::Tuple);
    const ConstArrayView<const Value*> expectedElementTypes = getElementsOfTupleType(tupleType);
    SLANG_ASSERT(expectedElementTypes.getCount() == tuple.elements.getCount());
    List<const BodyNode*> elements;
    List<const Value*> elementTypes;
    for (Index i = 0; i < tuple.elements.getCount(); i++)
    {
        BodyNode* element = checkPreparedTerm(context, tuple.elements[i], expectedElementTypes[i]);
        elements.add(element);
        elementTypes.add(element->classifier);
    }
    BodyNode* expr = createNode(BodyNodeClass::MakeTuple, tuple.syntax);
    expr->classifier = m_values.getTupleType(
        makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
    setChildren(expr, elements);
    return expr;
}

/// Prepare the member access `term`.
///
PreparedTerm Checker::prepareMemberTerm(const CheckContext& context, const CSTMemberTerm* term)
{
    const PreparedTerm prepared = prepareMemberWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return prepared;
    return applyGenericArguments(context, term, prepared, term->genericArguments);
}

/// Prepare the member access `term`, without the generic arguments that the term
/// states after the name of the member.
///
PreparedTerm Checker::prepareMemberWithoutGenericArguments(
    const CheckContext& context,
    const CSTMemberTerm* term)
{
    // Nothing is expected of the base of a member term, so we settle it. A diagnostic
    // has reported a base that is an error term.
    //
    BodyNode* base = settleTerm(context, prepareTerm(context, term->base));
    if (isErrorTerm(base))
        return makeErrorTerm(term);

    // A parameter group has no member of its own, and the term names a member of its
    // element.
    //
    base = getTermInsideParameterGroups(base);

    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);

    // The members of a module or of a type are the declarations of its member scope. A
    // base that is a proper value has the members of its type, which the term reaches
    // on that value. Any other base denotes the container itself: a module, a type, an
    // interface or a generic declaration. The term reaches a member through it, without
    // an instance. A type with an error has been reported, and we report nothing about
    // its members.
    //
    const bool baseIsProperValue = isProperValue(base);
    const Value* containerOfMembers = getContainerOfMembersOfBase(context, base);
    if (doesValueHaveError(containerOfMembers))
        return makeErrorTerm(term);

    // The struct `Vector` of the core module declares no member for the elements of a
    // vector: the compiler knows the names of the elements.
    //
    if (isProperValueOfCoreType(base, CoreType::Vector))
        return prepareElementsOfVectorByName(context, term, base);

    // A diagnostic has reported a name that finds no member.
    //
    const MembersWithName membersWithName =
        findMembersWithName(context, containerOfMembers, name, range);
    const ConstArrayView<const DeclBinding*> members = membersWithName.members;
    const Value* container = membersWithName.container;
    if (members.getCount() == 0)
        return makeErrorTerm(term);

    // Several members with one name are the candidates of a call when each of them is
    // overloadable, and leave the name ambiguous otherwise, as they do for a name that
    // a lookup finds.
    //
    if (doDeclarationsLeaveNameAmbiguous(members))
    {
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return makeErrorTerm(term);
    }

    // A member of an interface is a requirement, which a term cannot name through
    // the interface.
    //
    if (InterfaceDeclContent::contains(containerOfMembers))
    {
        reportMemberOfInterfaceWithoutWitness(context, range);
        return makeErrorTerm(term);
    }

    // Of the requirements that a term reaches through a witness, we handle those
    // that the checker judges.
    //
    if (membersWithName.witness)
    {
        if (!doesCheckerJudgeEveryRequirement(members))
        {
            reportRequirementThatCheckerDoesNotJudge(context, range);
            return makeErrorTerm(term);
        }
    }

    // A member of a module or of a type is used as a name that finds the member is: a
    // variable is a place, a function is a candidate of a call, and anything else is
    // what its declaration declares.
    //
    const DeclBinding* member = members[0];
    const DeclContentClass memberClass = getLeafContent(member)->contentClass;
    if (!baseIsProperValue)
    {
        if (memberClass == DeclContentClass::Field)
        {
            diagnose(context, Diagnostics::NoInstanceInScope{.name = name, .location = range});
            return makeErrorTerm(term);
        }
        if (members.getCount() == 1)
            return prepareReferenceToBinding(context, term, member, container);

        // A name that is reached through a module or a type gives a call no instance.
        //
        return makeOverloadSetTerm(context, term, name, members, container, InstanceOfCall());
    }

    // Of the members of an instance, we handle its fields, and its functions that are
    // called on an instance. Such functions are the candidates of a call that works on
    // the value of the base.
    //
    if (memberClass == DeclContentClass::Field)
        return prepareFieldOfInstance(context, term, member, base);
    if (!isEveryBindingFunction(members))
    {
        diagnoseNotSupportedYet(
            context,
            "a member of an instance that is neither a field nor a function",
            range);
        return makeErrorTerm(term);
    }

    // The language lets a call name a `static` function through an instance, which we
    // do not handle yet. One such function among the members makes us refuse them all,
    // because a call chooses among all the functions with the name, and the callee
    // that the language chooses could be the one that we leave out.
    //
    if (!isEveryFunctionCalledOnInstance(members))
    {
        diagnoseNotSupportedYet(
            context,
            "a `static` function that is named through an instance",
            range);
        return makeErrorTerm(term);
    }
    return makeOverloadSetTerm(
        context,
        term,
        name,
        members,
        container,
        makeInstanceOfCallFromBase(base));
}

// ## Conditionals
//

/// Create the expression of the type `type` that computes `condition`, and then
/// `valueWhenTrue` when the condition holds and `valueWhenFalse` when it does not.
///
BodyNode* Checker::createConditional(
    const CSTTerm* term,
    const Value* type,
    const BodyNode* condition,
    const BodyNode* valueWhenTrue,
    const BodyNode* valueWhenFalse)
{
    BodyNode* conditional = createNode(BodyNodeClass::Conditional, term);
    conditional->classifier = type;
    List<const BodyNode*> children;
    children.add(condition);
    children.add(valueWhenTrue);
    children.add(valueWhenFalse);
    setChildren(conditional, children);
    return conditional;
}

/// Does `second` alone, of the two terms `first` and `second`, have a fixed type?
///
static bool doesOnlySecondTermHaveFixedType(const PreparedTerm& first, const PreparedTerm& second)
{
    // A first term with a fixed type leaves the second not the only one.
    //
    if (doesTermHaveFixedType(first))
        return false;
    return doesTermHaveFixedType(second);
}

/// Prepare the conditional term `term`, which has the form `c ? a : b`.
///
PreparedTerm Checker::prepareConditionalTerm(
    const CheckContext& context,
    const CSTConditionalTerm* term)
{
    const BodyNode* condition = checkTermAsBool(context, prepareTerm(context, term->condition));
    const PreparedTerm whenTrue = prepareTerm(context, term->thenTerm);
    const PreparedTerm whenFalse = prepareTerm(context, term->elseTerm);

    // The two values of a conditional have one type, which is the type of the
    // conditional. The first value decides that type, and the second value is checked
    // against it, unless only the second value has a fixed type: the second value then
    // decides, so that a literal takes the type of the value that it stands beside. A
    // value without a fixed type that decides, as the first of two literals does,
    // decides with its default type, and a parameter group that decides does so with
    // its element. The type that is expected of the conditional does not help to decide
    // yet.
    //
    const BodyNode* valueWhenTrue = nullptr;
    const BodyNode* valueWhenFalse = nullptr;
    const Value* type = nullptr;
    if (doesOnlySecondTermHaveFixedType(whenTrue, whenFalse))
    {
        valueWhenFalse = settleTermAsProperValueInsideParameterGroups(context, whenFalse);
        type = valueWhenFalse->classifier;
        valueWhenTrue = checkPreparedTerm(context, whenTrue, type);
    }
    else
    {
        valueWhenTrue = settleTermAsProperValueInsideParameterGroups(context, whenTrue);
        type = valueWhenTrue->classifier;
        valueWhenFalse = checkPreparedTerm(context, whenFalse, type);
    }

    // A value with an error has been reported, and it leaves the conditional without
    // a type that both values have. The conditional is then a term with an error too,
    // so that the code around it does not report the same mistake again as a
    // conditional of the wrong type.
    //
    if (doesValueHaveError(valueWhenTrue->classifier))
        return makeErrorTerm(term);
    if (doesValueHaveError(valueWhenFalse->classifier))
        return makeErrorTerm(term);
    return makeCheckedTerm(
        term,
        createConditional(term, type, condition, valueWhenTrue, valueWhenFalse));
}

/// Prepare `term` as the application of `&&` or of `||`, whichever has the group
/// `operatorGroup`, to `firstOperand` and `secondOperand`.
///
PreparedTerm Checker::prepareLogicalOperatorTerm(
    const CheckContext& context,
    const CSTTerm* term,
    InfixOperatorGroup operatorGroup,
    const PreparedTerm& firstOperand,
    const PreparedTerm& secondOperand)
{
    SLANG_ASSERT(isGroupOfLogicalOperator(operatorGroup));
    const Value* typeOfBool = getCoreType(CoreType::Bool);
    const BodyNode* first = checkTermAsBool(context, firstOperand);
    const BodyNode* second = checkTermAsBool(context, secondOperand);

    // Each of the two operators is a conditional on its first operand, in which the
    // second operand is one value and a constant is the other: `a || b` is `true` when
    // `a` holds and `b` otherwise, and `a && b` is `b` when `a` holds and `false`
    // otherwise.
    //
    if (operatorGroup == InfixOperatorGroup::LogicalOr)
    {
        return makeCheckedTerm(
            term,
            createConditional(term, typeOfBool, first, createBoolConstant(term, true), second));
    }
    return makeCheckedTerm(
        term,
        createConditional(term, typeOfBool, first, second, createBoolConstant(term, false)));
}

// ## Calls
//

/// Prepare the `try` term `term`.
///
PreparedTerm Checker::prepareTryTerm(const CheckContext& context, const CSTTryTerm* term)
{
    // A `try` term stands before a call whose callee throws, so its operand is a
    // call: a call term or an application of an operator, with or without parentheses
    // around it.
    //
    const CSTTerm* operand = term->operand;
    while (auto parenthesized = as<CSTParenthesizedTerm>(operand))
        operand = parenthesized->term;
    if (auto call = as<CSTCallTerm>(operand))
        return prepareCallTerm(context, call, term);
    if (isOperatorApplication(operand))
        return prepareOperatorApplication(context, operand, term);

    // The parser has reported an operand that is an erroneous term. We report any
    // other operand, and go on with it as if the `try` did not stand before it.
    //
    if (is<CSTErrorTerm>(operand))
        return makeErrorTerm(term);
    diagnose(
        context,
        Diagnostics::TryClauseMustApplyToInvokeExpr{.expr = getRangeOfNode(*context.tree, term)});
    return prepareTerm(context, operand);
}

/// Prepare the subscript term `term`: an array type when the base of the term denotes a
/// type, and an element of an array when the base is a value or a place.
///
PreparedTerm Checker::prepareSubscriptTerm(
    const CheckContext& context,
    const CSTSubscriptTerm* term)
{
    return prepareSubscriptTermWithBase(context, term, settleBaseOfSubscript(context, term->base));
}

/// Prepare and settle `base`, the base of a subscript term.
///
/// A subscript term is an array type when its base is a type, so the function has to
/// tell whether the base is one. A tuple each of whose elements can be a proper type is
/// a tuple type here, as it is where a type is expected, and any other tuple is a
/// tuple of proper values.
///
/// Returns the checked term of the base.
///
BodyNode* Checker::settleBaseOfSubscript(const CheckContext& context, const CSTTerm* base)
{
    // Only a tuple waits to be told whether it is a type.
    //
    const PreparedTerm prepared = prepareTerm(context, base);
    if (prepared.kind != PreparedTerm::Kind::Tuple)
        return settleTerm(context, prepared);

    // A diagnostic has reported a tuple with an element that has an error, and such a
    // tuple does not say whether it is a tuple type.
    //
    if (doesTermHaveError(prepared))
        return createErrorExpr(base);

    // A tuple that checks against the kind of proper types is a tuple type. We check it
    // in a universe of its own, and discard the report of each element that is no
    // proper type.
    //
    if (BodyNode* tupleType =
            tryCheckPreparedTerm(context, prepared, m_values.getKindOfProperTypes()))
    {
        return tupleType;
    }

    // A tuple with an element that is no proper type is a tuple of values. We decide
    // that from the tuple alone, because the base of a subscript term is prepared
    // before anything says what the position of the term expects. A tuple that mixes
    // types and values, as `(Int, 3)` does, is therefore reported as a tuple of values
    // with an element that is a type.
    //
    return settleTerm(context, prepared);
}

/// Prepare the subscript term `term`, as `prepareSubscriptTerm` does, where `base` is
/// the settled base of the term.
///
PreparedTerm Checker::prepareSubscriptTermWithBase(
    const CheckContext& context,
    const CSTSubscriptTerm* term,
    BodyNode* base)
{
    // A diagnostic has reported a base with an error. Such a base does not say whether
    // the term is an array type or an element of an array, so we judge nothing about
    // the terms between the brackets. We prepare each of them all the same, so that a
    // mistake that preparing one finds is reported.
    //
    if (isErrorTerm(base))
    {
        const auto& argumentNodes = term->arguments->arguments;
        for (Index i = 0; i < argumentNodes.getCount(); i++)
        {
            auto positional = as<CSTPositionalArgument>(argumentNodes[i]);
            SLANG_ASSERT(positional);
            prepareTerm(context, positional->value);
        }
        return makeErrorTerm(term);
    }

    // A subscript term whose base is no proper value is an array type, whose element
    // type the base states. A diagnostic has reported why the term denotes no array
    // type when the type is the error value.
    //
    if (!isProperValue(base))
    {
        const Value* arrayType =
            getArrayTypeOfSubscriptTerm(context, term, makeCheckedTerm(term->base, base));
        if (isErrorValue(arrayType))
            return makeErrorTerm(term);
        return makeTermThatDenotesValue(context, term, arrayType);
    }

    // Any other base is a value or a place. A diagnostic has reported a type with an
    // error, and we report nothing about a subscript term whose base has such a type.
    //
    if (doesValueHaveError(base->classifier))
        return makeErrorTerm(term);

    // An index does not choose among parts of a parameter group itself, so the term
    // applies to the value that the group holds, which is its element.
    //
    base = getTermInsideParameterGroups(base);

    // The language lets a type declare subscripts, which the term then calls. We do
    // not handle the declarations of subscripts yet, so the bases that we handle are
    // those whose elements the compiler knows: an array, a vector and a structured
    // buffer, after each of which the term states one index.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (!doesTypeHaveBuiltInSubscript(base->classifier))
    {
        diagnoseNotSupportedYet(
            context,
            "a subscript of a value whose type is no array type, vector type or structured "
            "buffer type",
            range);
        return makeErrorTerm(term);
    }
    const auto& argumentNodes = term->arguments->arguments;
    if (argumentNodes.getCount() == 0)
    {
        diagnoseNotSupportedYet(context, "a subscript that states no index", range);
        return makeErrorTerm(term);
    }
    if (argumentNodes.getCount() > 1)
    {
        // The language has a diagnostic for several indices after an array, which
        // speaks of an array. Several indices after a vector or a structured buffer get
        // the report of a form that we do not handle.
        //
        if (isArrayType(base->classifier))
            diagnose(context, Diagnostics::MultiDimensionalArrayNotSupported{.expr = range});
        else
            diagnoseNotSupportedYet(
                context,
                "a subscript of a vector or of a structured buffer that states more than one "
                "index",
                range);
        return makeErrorTerm(term);
    }
    auto positional = as<CSTPositionalArgument>(argumentNodes[0]);
    SLANG_ASSERT(positional);
    BodyNode* index = checkIndexOfSubscript(context, positional->value);

    // An element of a structured buffer is no part of the value of the buffer, which
    // only names the memory that holds the elements. The element is a place when a
    // program can write the buffer, whether or not the buffer is a place, and a value
    // otherwise.
    //
    List<const BodyNode*> children;
    if (isStructuredBufferType(base->classifier))
    {
        BodyNode* expr = createNode(BodyNodeClass::BufferElement, term);
        expr->classifier = getElementTypeOfStructuredBufferType(base->classifier);
        expr->isPlace = isTypeOfCoreType(base->classifier, CoreType::RWStructuredBuffer);
        children.add(readIfPlace(base));
        children.add(index);
        setChildren(expr, children);
        if (expr->isPlace)
            expr->accesses = AccessSet(Access::Everything);
        return makeCheckedTerm(term, expr);
    }

    // An element of an array or of a vector is a part of it: a place when the array or
    // the vector is a place, and a value otherwise. A vector type has the form of an
    // array type, so `getElementTypeOfArrayType` gives the element type of either.
    //
    BodyNode* expr = createNode(BodyNodeClass::Element, term);
    expr->classifier = getElementTypeOfArrayType(base->classifier);
    expr->isPlace = base->isPlace;
    children.add(base);
    children.add(index);
    setChildren(expr, children);

    // The element allows what its array or its vector allows, which is no access for an
    // array or a vector that is no place.
    //
    expr->accesses = base->accesses;
    return makeCheckedTerm(term, expr);
}

/// Check `index`, the index of a subscript term, as a value of an integer type.
///
/// Returns the expression that computes the index: the value of the term, or the value
/// of the element inside a term that is a parameter group. Returns an error term, after
/// a report, for a term that is no value of an integer type.
///
BodyNode* Checker::checkIndexOfSubscript(const CheckContext& context, const CSTTerm* index)
{
    // A term that checks against `Int` is an index of that type. `Int` is the default
    // type of an integer literal, and it decides a term that waits for the type that is
    // expected of it, such as a call of functions that differ in their result types. A
    // term that is no `Int` can still be a value of another integer type, so we keep
    // what the check reports about such a term.
    //
    const PreparedTerm prepared = prepareTerm(context, index);
    UniverseContents reportsOfCheckAgainstInt;
    if (BodyNode* indexOfInt = tryCheckPreparedTerm(
            context,
            prepared,
            getCoreType(CoreType::Int),
            reportsOfCheckAgainstInt))
    {
        return indexOfInt;
    }

    // A term that settles as a value of another integer type, with no type expected of
    // it, is an index of that type.
    //
    if (BodyNode* indexOfOtherType = trySettleTermAsValueOfIntegerType(context, prepared))
        return indexOfOtherType;

    // A term that is neither gets the report that it is no `Int`.
    //
    commitContentsOfUniverse(context, reportsOfCheckAgainstInt);
    return createErrorExpr(index);
}

///
/// A member term whose base is a vector names elements of the vector by the letters of
/// their positions: `x`, `y`, `z` and `w` for the first four elements, or `r`, `g`, `b`
/// and `a` for the same four. The name `v.zx` names the third element and then the
/// first.
///

/// Get the position, in a vector, of the element that `letter` names in a member term:
/// 0 to 3 for a letter of `xyzw` or of `rgba`. Returns false for any other letter.
/// `outIsColorLetter` says which of the two sets the letter belongs to.
///
static bool tryGetPositionOfElementLetter(char letter, Index& outPosition, bool& outIsColorLetter)
{
    // Each of the two sets has a letter for each of the first four positions.
    //
    static const char kPositionLetters[] = "xyzw";
    static const char kColorLetters[] = "rgba";
    const Index countOfPositionsWithLetter = 4;
    for (Index position = 0; position < countOfPositionsWithLetter; position++)
    {
        if (letter == kPositionLetters[position])
        {
            outPosition = position;
            outIsColorLetter = false;
            return true;
        }
        if (letter == kColorLetters[position])
        {
            outPosition = position;
            outIsColorLetter = true;
            return true;
        }
    }
    return false;
}

/// The largest number of letters in a name that names elements of a vector, which is
/// the largest element count of the vector that such a name gives.
///
static const Index kMaxLetterCountOfElementsName = 4;

/// Get the positions, in a vector of `elementCount` elements, of the elements that
/// `name` names in a member term, in the order of the letters of the name.
///
/// Returns true, and sets `outPositions`, when `name` states between one and
/// `kMaxLetterCountOfElementsName` letters, all of one set, each of which names an
/// element that the vector has. Returns false, and leaves `outPositions` as it is, for
/// any other name.
///
static bool tryGetPositionsOfElementLetters(
    UnownedStringSlice name,
    int64_t elementCount,
    List<Index>& outPositions)
{
    // Each letter gives one element of the result, and a vector has at most
    // `kMaxLetterCountOfElementsName` elements, so the name has from one letter to that
    // many.
    //
    if (name.getLength() < 1)
        return false;
    if (name.getLength() > kMaxLetterCountOfElementsName)
        return false;

    List<Index> positions;
    bool isFirstLetterColorLetter = false;
    for (Index i = 0; i < name.getLength(); i++)
    {
        // Each letter is a letter of one of the two sets.
        //
        Index position = 0;
        bool isColorLetter = false;
        if (!tryGetPositionOfElementLetter(name[i], position, isColorLetter))
            return false;

        // The vector has an element at the position of the letter.
        //
        if (position >= elementCount)
            return false;

        // Every letter is of the set of the first letter.
        //
        if (i == 0)
            isFirstLetterColorLetter = isColorLetter;
        if (isColorLetter != isFirstLetterColorLetter)
            return false;
        positions.add(position);
    }
    outPositions = positions;
    return true;
}

/// Prepare the member term `term`, whose base is `vector`, a settled value or place of
/// a vector type without an error: the elements of the vector that the name of the term
/// names.
///
PreparedTerm Checker::prepareElementsOfVectorByName(
    const CheckContext& context,
    const CSTMemberTerm* term,
    BodyNode* vector)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);
    const Value* elementType = getElementTypeOfVectorType(vector->classifier);

    // We can tell whether a vector has the element at a position only when its element
    // count is a constant.
    //
    const Value* elementCount = getElementCountOfVectorType(vector->classifier);
    if (!isValueOfClass(elementCount, ValueClass::IntValue))
    {
        diagnoseNotSupportedYet(
            context,
            "a member of a vector whose element count is no constant",
            range);
        return makeErrorTerm(term);
    }

    List<Index> positions;
    if (!tryGetPositionsOfElementLetters(name, getIntegerOfIntValue(elementCount), positions))
    {
        StringBuilder typeText;
        appendValue(typeText, vector->classifier);
        diagnose(
            context,
            Diagnostics::NoElementsOfVectorWithName{
                .name = name,
                .type = typeText.produceString(),
                .location = range});
        return makeErrorTerm(term);
    }

    // One letter names one element, which is the element of the vector at a constant
    // index: a place when the vector is one, as the element that a subscript term names
    // is.
    //
    const Value* typeOfInt = getCoreType(CoreType::Int);
    List<const BodyNode*> children;
    if (positions.getCount() == 1)
    {
        BodyNode* index = createNode(BodyNodeClass::ValueExpr, term);
        index->classifier = typeOfInt;
        index->value = m_values.getIntValue(typeOfInt, int64_t(positions[0]));

        BodyNode* expr = createNode(BodyNodeClass::Element, term);
        expr->classifier = elementType;
        expr->isPlace = vector->isPlace;
        expr->accesses = vector->accesses;
        children.add(vector);
        children.add(index);
        setChildren(expr, children);
        return makeCheckedTerm(term, expr);
    }

    // Several letters name a vector of the named elements, in the order of the letters.
    // It is a value: we do not handle a write to several elements of a vector yet.
    //
    BodyNode* expr = createNode(BodyNodeClass::Swizzle, term);
    expr->classifier = getVectorTypeAt(context, elementType, positions.getCount());
    children.add(readIfPlace(vector));
    for (const Index position : positions)
    {
        BodyNode* constant = createNode(BodyNodeClass::ValueExpr, term);
        constant->classifier = typeOfInt;
        constant->value = m_values.getIntValue(typeOfInt, int64_t(position));
        children.add(constant);
    }
    setChildren(expr, children);
    return makeCheckedTerm(term, expr);
}

/// Prepare the call `term`. `tryTerm` is the `try` term whose operand the call is, or
/// null when the call is the operand of no `try` term.
///
PreparedTerm Checker::prepareCallTerm(
    const CheckContext& context,
    const CSTCallTerm* term,
    const CSTTryTerm* tryTerm)
{
    // The arguments are prepared whatever the callee turns out to be, so that a mistake
    // that preparing an argument finds is reported even when the callee has an error.
    //
    const auto& argumentNodes = term->arguments->arguments;
    const PreparedTerm callee =
        prepareCalleeOfCall(context, term->callee, argumentNodes.getCount());
    List<PreparedTerm> arguments;
    for (Index i = 0; i < argumentNodes.getCount(); i++)
    {
        auto positional = as<CSTPositionalArgument>(argumentNodes[i]);
        SLANG_ASSERT(positional);
        arguments.add(prepareTerm(context, positional->value));
    }

    // A diagnostic has reported a callee with an error, and the call gets no report of
    // its own.
    //
    if (doesTermHaveError(callee))
        return makeErrorTerm(term);

    const SourceRange range = getRangeOfNode(*context.tree, term);
    switch (callee.kind)
    {
    case PreparedTerm::Kind::OverloadSet:
        return resolveCall(
            context,
            term,
            callee.name,
            callee.candidates,
            arguments,
            callee.instance,
            tryTerm);

    // A call whose callee denotes a type creates a value of the type.
    //
    case PreparedTerm::Kind::Checked:
        {
            // We call no proper value yet, whatever its type is. The report at the end
            // of the function is the one for every callee that we do not call.
            //
            if (isProperValue(callee.expr))
                break;

            // Any other checked callee denotes a type, an interface, a module or a
            // generic declaration. Of those, only an array type, a vector type and a
            // nominal type are called: the tests below answer no for a module, for an
            // interface, for a generic declaration, and for a type that is no path,
            // such as a tuple type.
            //
            const Value* type = getValueOfTerm(context, callee.expr, Rate::Link);

            // A call with one argument that already is a value of the type creates
            // nothing: it is that value.
            //
            PreparedTerm explicitCoercion;
            const bool isExplicitCoercion = tryPrepareCallAsExplicitCoercion(
                context,
                term,
                type,
                arguments,
                tryTerm,
                explicitCoercion);
            if (isExplicitCoercion)
                return explicitCoercion;

            // A call of an array type creates an array from the values of its
            // elements. The struct `Array` declares no constructor for that, because
            // no constructor can declare a number of parameters that depends on the
            // value parameter of the struct.
            //
            if (isArrayType(type))
                return prepareCallOfArrayType(context, term, type, arguments, tryTerm);

            // A call of a vector type creates a vector from the values of its elements.
            // The struct `Vector` declares no constructor for that either. The
            // arguments can state the elements in order, with vectors among them that
            // state several elements each, and no constructor can declare such
            // parameters. One value can also state every element. A constructor could
            // declare that form, and we give both forms their meaning in one place.
            //
            if (isTypeOfCoreType(type, CoreType::Vector))
                return prepareCallOfVectorType(context, term, type, arguments, tryTerm);

            // A call of a nominal type creates a value of the type, with one of its
            // constructors. No other type declares a constructor.
            //
            const DeclRef<NominalTypeDeclContent> nominalType = as<NominalTypeDeclContent>(type);
            if (!nominalType)
                break;
            const DeclContent* typeContent = getContentOfPath(nominalType);

            // The call reaches each constructor through the type, so a constructor
            // of a generic nominal type is reached at the generic arguments of the
            // type.
            //
            List<CandidateOfCall> constructors;
            for (const DeclBinding* member : typeContent->memberScope->bindings)
            {
                if (getLeafContent(member)->contentClass != DeclContentClass::Constructor)
                    continue;
                constructors.add(makeCandidateWithoutStatedGenericArguments(
                    getReferenceToMember(context, nominalType, member)));
            }
            // A constructor creates the instance that it works on, so the call gives
            // it none. The callee term names a type, and states no generic arguments
            // for a constructor.
            //
            return resolveCall(
                context,
                term,
                typeContent->binding->name,
                constructors,
                arguments,
                InstanceOfCall(),
                tryTerm);
        }

    default:
        break;
    }

    // The language has other things that a call can name, such as a value of a
    // function type and a generic nominal type without its generic arguments, and we
    // handle none of them yet.
    //
    diagnoseNotSupportedYet(
        context,
        "a call whose callee is neither a function nor a struct or enum type",
        range);
    return makeErrorTerm(term);
}

bool Checker::tryPrepareCallAsExplicitCoercion(
    const CheckContext& context,
    const CSTCallTerm* term,
    const Value* type,
    const List<PreparedTerm>& arguments,
    const CSTTryTerm* tryTerm,
    PreparedTerm& outTerm)
{
    // An explicit coercion states the one value that it coerces.
    //
    if (arguments.getCount() != 1)
        return false;

    // An explicit coercion cannot throw, and a `try` term reports an operand that
    // cannot. We leave that report to the call of a constructor, which makes it.
    //
    if (tryTerm)
        return false;

    // Only a proper type classifies proper values, so no argument checks against a
    // callee that denotes anything else, such as an interface or a module.
    //
    if (!ProperType::contains(type))
        return false;

    // The call is an explicit coercion when the check of its argument against the type
    // reports no error. We discard what any other check reports, because the call then
    // creates a value, and reports as such a call.
    //
    Universe universe(context);
    BodyNode* value = checkPreparedTerm(context, arguments[0], type);
    if (universe.hasReportedError())
        return false;
    universe.commit();
    outTerm = makeCheckedTerm(term, value);
    return true;
}

/// Prepare `callee`, the callee term of a call that states `argumentCount` arguments.
///
/// The callee `T[]`, an array type that states no element count, is the type of the
/// arrays of `argumentCount` elements of the type `T`. The function prepares every
/// other callee as `prepareTerm` does, which does not use `argumentCount`.
///
PreparedTerm Checker::prepareCalleeOfCall(
    const CheckContext& context,
    const CSTTerm* callee,
    Index argumentCount)
{
    // The array type `T[]` states no element count. As the callee of a call, it is
    // the type of the arrays of as many elements as the call states arguments, so
    // `Int[](1, 2, 3)` creates a value of the type `Int[3]`. Any other callee is
    // prepared as a term is anywhere else.
    //
    auto subscript = as<CSTSubscriptTerm>(callee);
    if (!subscript)
        return prepareTerm(context, callee);
    if (subscript->arguments->arguments.getCount() != 0)
        return prepareTerm(context, callee);

    // With a base that is a proper value, the term means what it means anywhere else,
    // so we prepare it as a subscript term. An error term is such a base.
    //
    BodyNode* base = settleBaseOfSubscript(context, subscript->base);
    if (isProperValue(base))
        return prepareSubscriptTermWithBase(context, subscript, base);

    // The base states the element type, and the number of the arguments is the element
    // count. The two are the generic arguments of the struct `Array`, as they are where
    // the term states a count. The count is a constant of the type `Int` that stands
    // for no source text, and no report is about it, so it can take the callee as its
    // syntax. A diagnostic has reported why the two give no array type when the type is
    // the error value.
    //
    const Value* elementCount =
        m_values.getIntValue(getCoreType(CoreType::Int), int64_t(argumentCount));
    const Value* arrayType = getArrayTypeAtPreparedArguments(
        context,
        makeCheckedTerm(subscript->base, base),
        makeTermThatDenotesValue(context, callee, elementCount),
        getRangeOfNode(*context.tree, callee));
    if (isErrorValue(arrayType))
        return makeErrorTerm(callee);
    return makeTermThatDenotesValue(context, callee, arrayType);
}

/// Prepare the call `term` whose callee is the array type `arrayType`: an array whose
/// elements are the values of `arguments`, the prepared arguments of the call.
/// `tryTerm` is as `prepareCallTerm` takes it.
///
PreparedTerm Checker::prepareCallOfArrayType(
    const CheckContext& context,
    const CSTCallTerm* term,
    const Value* arrayType,
    const List<PreparedTerm>& arguments,
    const CSTTryTerm* tryTerm)
{
    // The call states the value of each element, so we compare the number of its
    // arguments with the element count, which must then be a constant. The element
    // count can also be a generic value parameter or a stuck call. The checker does not
    // know the value of such a count, so we have nothing that could compare the number
    // of the arguments with it.
    //
    const Value* elementType = getElementTypeOfArrayType(arrayType);
    const Value* elementCount = getElementCountOfArrayType(arrayType);
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (!isValueOfClass(elementCount, ValueClass::IntValue))
    {
        diagnoseNotSupportedYet(
            context,
            "a call of an array type whose element count is no constant",
            range);
        return makeErrorTerm(term);
    }

    // A call with another number of arguments than the array has elements is a call
    // that the array type does not take, and we report it as we report a call that
    // no function takes.
    //
    if (getIntegerOfIntValue(elementCount) != arguments.getCount())
    {
        StringBuilder nameOfArrayType;
        appendValue(nameOfArrayType, arrayType);
        StringBuilder argumentTypes;
        appendTypesOfArguments(context, argumentTypes, arguments);
        diagnose(
            context,
            Diagnostics::NoApplicableOverloadForNameWithArgs{
                .name = nameOfArrayType.produceString(),
                .args = argumentTypes.produceString(),
                .expr = range});
        return makeErrorTerm(term);
    }

    // Each argument is the value of one element, in the order of the elements, and
    // the type of the elements is expected of it.
    //
    BodyNode* expr = createNode(BodyNodeClass::MakeArray, term);
    expr->classifier = arrayType;
    List<const BodyNode*> elements;
    for (const PreparedTerm& argument : arguments)
        elements.add(checkPreparedTerm(context, argument, elementType));
    setChildren(expr, elements);
    return makeCheckedTermOfCreationAndReportTry(context, term, expr, tryTerm);
}

/// Make the prepared term of the kind `Checked` for the call `term`, whose callee is an
/// array type or a vector type and whose checked term is `expr`, which creates a value
/// of that type. `tryTerm` is as `prepareCallTerm` takes it.
///
/// Where the call is the operand of a `try` term, the function reports that term,
/// because the creation throws nothing, and the prepared term that it returns has the
/// `try` term as its syntax.
///
PreparedTerm Checker::makeCheckedTermOfCreationAndReportTry(
    const CheckContext& context,
    const CSTCallTerm* term,
    BodyNode* expr,
    const CSTTryTerm* tryTerm)
{
    if (!tryTerm)
        return makeCheckedTerm(term, expr);

    // The creation of an array or of a vector throws nothing, so a `try` term before it
    // is a mistake that takes nothing from the call, as it is before a call of a
    // function that does not throw.
    //
    StringBuilder nameOfType;
    appendValue(nameOfType, expr->classifier);
    diagnose(
        context,
        Diagnostics::TryInvokeCalleeShouldThrow{
            .callee = nameOfType.produceString(),
            .expr = getRangeOfNode(*context.tree, tryTerm)});
    return makeCheckedTerm(tryTerm, expr);
}

/// Get the vector type of `argument`, an argument of a call of a vector type with the
/// element type `elementType`, when the argument is a vector with that element type and
/// a constant element count, or a parameter group that stands for such a vector. Such
/// an argument states as many elements as the vector has.
///
/// Returns null for every other argument, which the call takes as the value of one
/// element. `argument` must have no error.
///
const Value* Checker::findVectorTypeOfArgumentOfVectorCall(
    const CheckContext& context,
    const PreparedTerm& argument,
    const Value* elementType)
{
    // We tell a vector from the value of one element by the type that the argument has
    // when nothing is expected of it. An argument without such a type, such as a call
    // that several functions could take, is checked as the value of one element.
    //
    const Value* defaultType = findDefaultType(context, argument);
    if (!defaultType)
        return nullptr;

    // A parameter group stands where its element does, so an argument that is a
    // parameter group states what its element states.
    //
    const Value* typeOfStatedValue = getTypeInsideParameterGroupTypes(defaultType);
    if (!isTypeOfCoreType(typeOfStatedValue, CoreType::Vector))
        return nullptr;
    if (getElementTypeOfVectorType(typeOfStatedValue) != elementType)
        return nullptr;
    if (!isValueOfClass(getElementCountOfVectorType(typeOfStatedValue), ValueClass::IntValue))
        return nullptr;
    return typeOfStatedValue;
}

/// The form of the arguments of a call of a vector type, which creates a vector from
/// the values of its elements.
///
enum class FormOfVectorArguments
{
    /// One argument that is no vector of elements gives the value of every element.
    ///
    OneValueForEveryElement,

    /// The arguments give the elements in order, and as many as the vector has.
    ///
    ElementsInOrder,

    /// The arguments give elements in order, and another number of them than the vector
    /// has, so the call is a mistake.
    ///
    ElementsInOrderOfWrongCount,
};

/// Get the form of the arguments of a call of a vector type with `elementCount`
/// elements. `argumentCount` is the number of the arguments, `statedElementCount` is
/// the number of elements that they give in order, and `isAnyArgumentVectorOfElements`
/// says whether one of them is a vector of elements.
///
static FormOfVectorArguments getFormOfVectorArguments(
    Index argumentCount,
    Index statedElementCount,
    bool isAnyArgumentVectorOfElements,
    int64_t elementCount)
{
    // One argument that is no vector of elements states the value of every element.
    //
    if (argumentCount == 1)
    {
        if (!isAnyArgumentVectorOfElements)
            return FormOfVectorArguments::OneValueForEveryElement;
    }

    // Any other arguments give the elements in order.
    //
    if (statedElementCount == elementCount)
        return FormOfVectorArguments::ElementsInOrder;
    return FormOfVectorArguments::ElementsInOrderOfWrongCount;
}

/// Prepare the call `term` whose callee is the vector type `vectorType`: a vector whose
/// elements `arguments`, the prepared arguments of the call, state. `tryTerm` is as
/// `prepareCallTerm` takes it.
///
/// An argument that is a vector with the element type of `vectorType` and a constant
/// element count is a *vector of elements*, and so is a parameter group that stands for
/// such a vector. The arguments state the elements in one of two ways:
///
/// - One argument that is no vector of elements states the value of every element.
/// - Otherwise the arguments state the elements in order. A vector of elements states
///   as many elements as it has, and every other argument states one element.
///
PreparedTerm Checker::prepareCallOfVectorType(
    const CheckContext& context,
    const CSTCallTerm* term,
    const Value* vectorType,
    const List<PreparedTerm>& arguments,
    const CSTTryTerm* tryTerm)
{
    // As for a call of an array type, we compare the number of elements that the
    // arguments state with the element count, which must then be a constant.
    //
    const Value* elementType = getElementTypeOfVectorType(vectorType);
    const Value* elementCount = getElementCountOfVectorType(vectorType);
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (!isValueOfClass(elementCount, ValueClass::IntValue))
    {
        diagnoseNotSupportedYet(
            context,
            "a call of a vector type whose element count is no constant",
            range);
        return makeErrorTerm(term);
    }

    // We cannot tell how many elements an argument with an error states. A diagnostic
    // has reported that argument, and the call gets no report of its own.
    //
    for (const PreparedTerm& argument : arguments)
    {
        if (doesTermHaveError(argument))
            return makeErrorTerm(term);
    }

    // A vector of elements keeps its own type and states as many elements as it has.
    // Every other argument is expected to have the type of the elements, and states one
    // element.
    //
    Index statedElementCount = 0;
    bool isAnyArgumentVectorOfElements = false;
    List<const Value*> expectedTypes;
    for (const PreparedTerm& argument : arguments)
    {
        const Value* vectorTypeOfArgument =
            findVectorTypeOfArgumentOfVectorCall(context, argument, elementType);
        if (!vectorTypeOfArgument)
        {
            statedElementCount += 1;
            expectedTypes.add(elementType);
            continue;
        }
        isAnyArgumentVectorOfElements = true;
        statedElementCount +=
            Index(getIntegerOfIntValue(getElementCountOfVectorType(vectorTypeOfArgument)));
        expectedTypes.add(vectorTypeOfArgument);
    }

    BodyNodeClass nodeClass = BodyNodeClass::MakeVector;
    const FormOfVectorArguments formOfArguments = getFormOfVectorArguments(
        arguments.getCount(),
        statedElementCount,
        isAnyArgumentVectorOfElements,
        getIntegerOfIntValue(elementCount));
    switch (formOfArguments)
    {
    case FormOfVectorArguments::OneValueForEveryElement:
        nodeClass = BodyNodeClass::MakeVectorFromScalar;
        break;

    case FormOfVectorArguments::ElementsInOrder:
        break;

    // A call whose arguments state another number of elements than the vector has is a
    // call that the vector type does not take, and we report it as we report a call
    // that no function takes.
    //
    case FormOfVectorArguments::ElementsInOrderOfWrongCount:
        {
            StringBuilder nameOfVectorType;
            appendValue(nameOfVectorType, vectorType);
            StringBuilder argumentTypes;
            appendTypesOfArguments(context, argumentTypes, arguments);
            diagnose(
                context,
                Diagnostics::NoApplicableOverloadForNameWithArgs{
                    .name = nameOfVectorType.produceString(),
                    .args = argumentTypes.produceString(),
                    .expr = range});
            return makeErrorTerm(term);
        }
    }

    BodyNode* expr = createNode(nodeClass, term);
    expr->classifier = vectorType;
    List<const BodyNode*> parts;
    for (Index i = 0; i < arguments.getCount(); i++)
        parts.add(checkPreparedTerm(context, arguments[i], expectedTypes[i]));
    setChildren(expr, parts);
    return makeCheckedTermOfCreationAndReportTry(context, term, expr, tryTerm);
}

/// Prepare `term`, an application of an operator: an infix term, a prefix operator
/// term or a postfix operator term. `tryTerm` is the `try` term whose operand the
/// application is, or null when the application is the operand of no `try` term.
///
PreparedTerm Checker::prepareOperatorApplication(
    const CheckContext& context,
    const CSTTerm* term,
    const CSTTryTerm* tryTerm)
{
    switch (term->nodeClass)
    {
    case CSTNodeClass::InfixTerm:
        {
            auto infix = static_cast<const CSTInfixTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                infix->operatorToken,
                infix->left,
                infix->right,
                tryTerm);
        }
    case CSTNodeClass::PrefixOperatorTerm:
        {
            auto prefix = static_cast<const CSTPrefixOperatorTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                prefix->operatorToken,
                prefix->operand,
                nullptr,
                tryTerm);
        }
    case CSTNodeClass::PostfixOperatorTerm:
        {
            auto postfix = static_cast<const CSTPostfixOperatorTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                postfix->operatorToken,
                postfix->operand,
                nullptr,
                tryTerm);
        }
    default:
        SLANG_UNREACHABLE("a term that is no application of an operator");
    }
}

/// Is `term` a postfix operator term whose operand denotes a proper type? `operand` is
/// the prepared operand of the term.
///
bool Checker::isPostfixOperatorTermAfterType(const CSTTerm* term, const PreparedTerm& operand)
{
    if (term->nodeClass != CSTNodeClass::PostfixOperatorTerm)
        return false;

    // A checked term denotes a proper type when the kind of proper types is its
    // classifier. A prepared term of any other kind waits for something. Of the forms
    // that wait, a tuple can be a tuple type, and we do not take it for one here: the
    // caller then reports the operator as a name that no function has.
    //
    if (operand.kind != PreparedTerm::Kind::Checked)
        return false;
    return operand.expr->classifier == m_values.getKindOfProperTypes();
}

/// Prepare `term` as an application of the operator at `operatorToken` to
/// `firstOperand`, and to `secondOperand` when the operator stands between two
/// operands. `tryTerm` is the `try` term whose operand the application is, or null
/// when the application is the operand of no `try` term.
///
PreparedTerm Checker::prepareOperatorTerm(
    const CheckContext& context,
    const CSTTerm* term,
    TokenIndex operatorToken,
    const CSTTerm* firstOperand,
    const CSTTerm* secondOperand,
    const CSTTryTerm* tryTerm)
{
    List<PreparedTerm> arguments;
    arguments.add(prepareTerm(context, firstOperand));
    if (secondOperand)
        arguments.add(prepareTerm(context, secondOperand));

    const SourceRange operatorRange = getRangeOfToken(*context.tree, operatorToken);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, operatorToken);

    // `&&` and `||` are no calls, because they do not always evaluate their second
    // operand. A `try` term before one of them stands before no call, so we report
    // the term, and go on as if it did not stand there. Only an operator that stands
    // between two operands has an infix group.
    //
    if (secondOperand)
    {
        const LexemeKind operatorKind = context.tree->tokenList->tokens[operatorToken].getKind();
        const InfixOperatorGroup operatorGroup = getOperatorInfo(operatorKind).infixGroup;
        if (isGroupOfLogicalOperator(operatorGroup))
        {
            if (tryTerm)
            {
                const SourceRange rangeOfTry = getRangeOfNode(*context.tree, tryTerm);
                diagnose(context, Diagnostics::TryClauseMustApplyToInvokeExpr{.expr = rangeOfTry});
            }
            return prepareLogicalOperatorTerm(
                context,
                term,
                operatorGroup,
                arguments[0],
                arguments[1]);
        }
    }

    // Any other operator is the name of the functions that implement it, and a lookup
    // finds them as it finds the functions of any name. A compound assignment is such
    // an operator: its functions take the first operand as a place that they change.
    //
    const LookupFromCode lookup = lookUpNameFromCode(context, context.scope, name);
    List<CandidateOfCall> candidates;
    for (const LookupItem& item : lookup.result.items)
    {
        // A declaration that is no function implements no operator, and a function
        // implements the operators of its own fixity.
        //
        if (!isFunction(item.binding))
            continue;
        if (!doesFixityOfFunctionFit(item.binding, term->nodeClass))
            continue;
        candidates.add(
            makeCandidateWithoutStatedGenericArguments(getReferenceThroughContainerOrFromInside(
                context,
                item.binding,
                findContainerOfLookupItem(lookup, item))));
    }
    if (candidates.getCount() == 0)
    {
        // A postfix operator after a type forms a type, as `Int*` forms a pointer type.
        // No function implements such an operator: the type needs a declaration of the
        // core module that it does not have yet.
        //
        if (isPostfixOperatorTermAfterType(term, arguments[0]))
        {
            const SourceRange rangeOfTerm = getRangeOfNode(*context.tree, term);
            diagnoseNotSupportedYet(context, "a type of this form", rangeOfTerm);
            return makeErrorTerm(term);
        }
        diagnose(
            context,
            Diagnostics::UndefinedIdentifier{.name = name, .location = operatorRange});
        return makeErrorTerm(term);
    }

    // An operator works on its operands alone, so the call gives its function no
    // instance, and an operator token states no generic arguments.
    //
    return resolveCall(context, term, name, candidates, arguments, InstanceOfCall(), tryTerm);
}

/// Append to `builder` the default types of `arguments`, between parentheses, for a
/// message. An argument without a default type is described by what it is.
///
void Checker::appendTypesOfArguments(
    const CheckContext& context,
    StringBuilder& builder,
    const List<PreparedTerm>& arguments)
{
    builder << "(";
    for (Index i = 0; i < arguments.getCount(); i++)
    {
        if (i != 0)
            builder << ", ";
        appendDefaultTypeOrDescriptionOfTerm(context, builder, arguments[i]);
    }
    builder << ")";
}

/// Append to `builder` the default type of `term`, for a message, or what the term is
/// when it has no default type.
///
void Checker::appendDefaultTypeOrDescriptionOfTerm(
    const CheckContext& context,
    StringBuilder& builder,
    const PreparedTerm& term)
{
    if (const Value* type = findDefaultType(context, term))
    {
        appendValue(builder, type);
        return;
    }

    switch (term.kind)
    {
    // A checked term that is no proper value has no proper type as its classifier, and
    // we say what it denotes.
    //
    case PreparedTerm::Kind::Checked:
        builder << "<";
        appendDescriptionOfTerm(context, builder, term);
        builder << ">";
        return;

    case PreparedTerm::Kind::OverloadSet:
        builder << "<function '" << term.name << "'>";
        return;

    // A pending call whose defaults choose a callee has no default type only when the
    // call of that callee has a mistake, and we name the type that the call would have.
    // Any other pending call is one that its defaults do not decide.
    //
    case PreparedTerm::Kind::PendingCall:
        if (term.calleeWithoutExpectedType)
        {
            const Value* funcType = getTypeOfReference(context, term.calleeWithoutExpectedType);
            appendValue(builder, getResultTypeOfFuncType(funcType));
            return;
        }
        builder << "<ambiguous call of '" << term.name << "'>";
        return;

    // A tuple without a default type has an element without one, and we describe each
    // of its elements.
    //
    case PreparedTerm::Kind::Tuple:
        builder << "(";
        for (Index i = 0; i < term.elements.getCount(); i++)
        {
            if (i != 0)
                builder << ", ";
            appendDefaultTypeOrDescriptionOfTerm(context, builder, term.elements[i]);
        }
        builder << ")";
        return;

    default:
        SLANG_UNREACHABLE("a prepared term of this kind has a default type");
    }
}

/// Do the first `types.getCount()` parameters of `params` have the types of `types`, in
/// order? `params` must hold at least as many parameters as `types` holds types.
///
static bool doFirstParamsHaveTypes(
    ConstArrayView<const Value*> params,
    const List<const Value*>& types)
{
    for (Index i = 0; i < types.getCount(); i++)
    {
        if (getTypeOfFuncTypeParam(params[i]) != types[i])
            return false;
    }
    return true;
}

/// Find, among `candidates`, the one function whose declared parameters have the
/// default types of `arguments`. Returns null when no candidate has them, or more than
/// one.
///
/// Each candidate must declare a parameter for each argument. A parameter that a
/// candidate declares after those, for which the call passes a default value, does not
/// help to choose.
///
const Value* Checker::findCandidateOfDefaultTypes(
    const CheckContext& context,
    const List<const Value*>& candidates,
    const List<PreparedTerm>& arguments)
{
    // The default type of an argument is the same for every candidate.
    //
    List<const Value*> defaultTypes;
    for (const PreparedTerm& argument : arguments)
        defaultTypes.add(findDefaultType(context, argument));

    const Value* candidateOfDefaultTypes = nullptr;
    for (const Value* candidate : candidates)
    {
        const Value* funcType = getTypeOfReference(context, candidate);
        const ConstArrayView<const Value*> params =
            getDeclaredParamsOfFuncType(funcType, getBindingOfPath(candidate));
        SLANG_ASSERT(params.getCount() >= arguments.getCount());
        if (!doFirstParamsHaveTypes(params, defaultTypes))
            continue;

        // A second such candidate leaves the choice open.
        //
        if (candidateOfDefaultTypes)
            return nullptr;
        candidateOfDefaultTypes = candidate;
    }
    return candidateOfDefaultTypes;
}

const Value* Checker::findDefaultType(const CheckContext& context, const PreparedTerm& prepared)
{
    // The default type of a term is the type of the term as `settleTerm` settles it, so
    // we settle the term. We do so in a universe that we discard, because the question
    // reports nothing: the term is settled or checked again where the code uses it, and
    // reports there. A term whose settling reports an error is one that its defaults do
    // not settle, and such a term has no default type.
    //
    Universe universe(context);
    const BodyNode* settled = settleTerm(context, prepared);
    if (universe.hasReportedError())
        return nullptr;

    // A term that is no proper value has no proper type as its classifier, and no
    // default type. An error term, which a diagnostic has reported, has the error value
    // as its type.
    //
    if (!isProperValue(settled))
        return nullptr;
    return settled->classifier;
}

bool Checker::doesTermHaveError(const PreparedTerm& prepared) const
{
    switch (prepared.kind)
    {
    // A checked term has the errors of its classifier. An error term is a checked term
    // whose classifier is the error value, so this case covers it.
    //
    case PreparedTerm::Kind::Checked:
        return doesValueHaveError(prepared.expr->classifier);

    // A tuple has the errors of its elements.
    //
    case PreparedTerm::Kind::Tuple:
        for (const PreparedTerm& element : prepared.elements)
        {
            if (doesTermHaveError(element))
                return true;
        }
        return false;

    // A literal and a name of functions hold nothing that could have an error, and a
    // pending call holds no argument with an error: `makeTermOfCallWithCandidatesLeft`
    // makes an error term of a call with such an argument.
    //
    default:
        return false;
    }
}

bool Checker::doesAnyTermHaveError(const List<PreparedTerm>& terms) const
{
    for (const PreparedTerm& term : terms)
    {
        if (doesTermHaveError(term))
            return true;
    }
    return false;
}

/// Can the literal `literal` have the type `type`?
///
/// A literal can have its default type. An integer literal can also have each integer
/// type of the core module that holds its integer on every target, and a literal of
/// either kind can have each floating-point type of the core module.
///
bool Checker::canLiteralHaveType(const PreparedTerm& literal, const Value* type)
{
    SLANG_ASSERT(literal.kind == PreparedTerm::Kind::Literal);
    if (literal.defaultType == type)
        return true;

    // Any other type that a literal can have is a scalar type of the core module.
    //
    CoreType coreType = CoreType::Count;
    if (!tryGetScalarCoreTypeOfType(type, coreType))
        return false;
    switch (getSortOfScalarCoreType(coreType))
    {
    // A floating-point literal states a number that need not be an integer, so it is a
    // value of no integer type. An `IntValue` holds the bits of the integer of a
    // literal, which is never negative.
    //
    case ScalarSort::SignedInteger:
    case ScalarSort::UnsignedInteger:
        if (!isValueOfClass(literal.value, ValueClass::IntValue))
            return false;
        return uint64_t(getIntegerOfIntValue(literal.value)) <=
               getLargestIntegerOfScalarCoreType(coreType);

    case ScalarSort::FloatingPoint:
        return true;

    // No literal of a number is a truth value.
    //
    case ScalarSort::TruthValue:
        return false;
    }
    SLANG_UNREACHABLE("a sort that no scalar core type has");
}

ParamOfCallee getParamOfCallee(
    const DeclBinding* function,
    ConstArrayView<const Value*> params,
    Index index)
{
    ParamOfCallee param;
    param.type = getTypeOfFuncTypeParam(params[index]);
    param.passingMode = getPassingModeOfFuncTypeParam(params[index]);
    param.name = getLeafContent(function)->parameterScope->bindings[index]->name;
    return param;
}

BodyNode* Checker::passArgument(
    const CheckContext& context,
    const PreparedTerm& argument,
    const ParamOfCallee& param)
{
    // A parameter takes an argument of a type that it takes, and a parameter that takes
    // a place takes only a place.
    //
    BodyNode* argumentOfType = checkTypeOfArgument(context, argument, param);
    if (!doesPassingModeTakePlace(param.passingMode))
        return argumentOfType;
    return checkPlaceOfArgument(context, argumentOfType, param);
}

BodyNode* Checker::checkTypeOfArgument(
    const CheckContext& context,
    const PreparedTerm& argument,
    const ParamOfCallee& param)
{
    // A parameter that takes a value takes the argument as a value of its type.
    //
    if (!doesPassingModeTakePlace(param.passingMode))
        return checkPreparedTerm(context, argument, param.type);

    // A parameter that takes a place takes the place that the argument denotes. A place
    // holds a value of one type, so the type of the parameter decides nothing about an
    // argument that waits for a type, and we settle the argument.
    //
    BodyNode* settled = settleTerm(context, argument);

    // A diagnostic has reported an error term, and we cannot tell which type the term
    // that the code means has.
    //
    if (isErrorTerm(settled))
        return settled;

    // The callee uses the place that it takes as one that holds a value of the type of
    // the parameter, so that place must hold a value of exactly that type. The place is
    // the one that the argument denotes, or the place of an element inside an argument
    // that is a parameter group.
    //
    const ImplicitConversion conversion = findImplicitConversion(settled->classifier, param.type);
    switch (conversion.kind)
    {
    case ImplicitConversion::Kind::Identity:
        return settled;

    // The argument is a parameter group, and an element inside it is a place that holds
    // a value of the type of the parameter, so the parameter takes the place of that
    // element. The place allows reading alone, so `checkPlaceOfArgument` reports it for
    // a passing mode that needs another access.
    //
    case ImplicitConversion::Kind::ElementOfParameterGroup:
        return createElementOfNestedParameterGroups(
            readIfPlace(settled),
            conversion.parameterGroupCount);

    // A diagnostic has reported the error that keeps us from telling whether the place
    // holds a value of the type of the parameter. Whether the argument denotes a place
    // does not depend on that type, so the argument stands as it is, and
    // `checkPlaceOfArgument` can still report an argument that is no place.
    //
    case ImplicitConversion::Kind::BlockedByError:
        return settled;

    // The place holds a value of another type, which we report as we report a value
    // that has no conversion to the type of the parameter. A conversion that computes a
    // new value gives the callee no place to take. When the checker gains such a
    // conversion, its kind belongs with this case, and gets the same report.
    //
    case ImplicitConversion::Kind::None:
        reportTermWithoutImplicitConversion(context, settled, param.type);
        return createErrorExpr(settled->syntaxNode);
    }
    SLANG_UNREACHABLE("a conversion has no kind");
}

BodyNode* Checker::checkPlaceOfArgument(
    const CheckContext& context,
    BodyNode* argumentOfType,
    const ParamOfCallee& param)
{
    SLANG_ASSERT(doesPassingModeTakePlace(param.passingMode));

    // A diagnostic has reported an error term, and we cannot tell whether the term that
    // the code means denotes a place.
    //
    if (isErrorTerm(argumentOfType))
        return argumentOfType;

    // The callee does to the place what the passing mode of the parameter says, so the
    // argument must denote a place that allows it. A term that denotes no place, as a
    // call does, allows no access.
    //
    const Access::Enum neededAccess = getAccessThatPassingModeNeeds(param.passingMode);
    if ((argumentOfType->accesses & neededAccess) == 0)
    {
        diagnose(
            context,
            Diagnostics::ArgumentExpectedLvalue{
                .param = param.name,
                .arg = getRangeOfNode(*context.tree, argumentOfType->syntaxNode)});
        return createErrorExpr(argumentOfType->syntaxNode);
    }
    return argumentOfType;
}

bool Checker::canPass(
    const CheckContext& context,
    const PreparedTerm& argument,
    const ParamOfCallee& param)
{
    // The universe holds what passing the argument reports, and nothing uses the
    // expression that passing builds.
    //
    Universe universe(context);
    passArgument(context, argument, param);
    return !universe.hasReportedError();
}

/// Get the callees of `candidates`, in their order.
///
static List<const Value*> getCalleesOfCandidates(const List<ApplicableCandidate>& candidates)
{
    List<const Value*> callees;
    for (const ApplicableCandidate& candidate : candidates)
        callees.add(candidate.callee);
    return callees;
}

/// Note `judgment`, a judgment of the kind `NotApplicable` about a candidate of a call,
/// in `ioClosest`, which holds the closest candidates among those that the checker has
/// judged before. The function takes the reports of the judgment when the candidate is
/// the first of the closest candidates.
///
static void noteInapplicableCandidate(
    JudgmentOfCandidate& judgment,
    ClosestInapplicableCandidates& ioClosest)
{
    SLANG_ASSERT(judgment.kind == JudgmentOfCandidate::Kind::NotApplicable);

    // A candidate that fails at an earlier step than the closest candidates so far is
    // none of the closest, and one that fails at the same step is one more of them.
    //
    if (ioClosest.count != 0)
    {
        if (judgment.failedStep < ioClosest.failedStep)
            return;
        if (judgment.failedStep == ioClosest.failedStep)
        {
            ioClosest.count++;
            return;
        }
    }

    // Any other candidate is the first that is not applicable, or fails at a later step
    // than each one before it, so it alone is the closest so far.
    //
    ioClosest.count = 1;
    ioClosest.failedStep = judgment.failedStep;
    ioClosest.reportsOfCallOfFirst = _Move(judgment.reportsOfCall);
}

/// Resolve the call `term`: choose its callee among `candidates`, the candidates of the
/// call, which are functions with the name `name`, for the arguments `arguments`.
/// `instance` is the instance on which a candidate is called when it takes one, and
/// gives no instance when the call gives none. `tryTerm` is the `try` term whose
/// operand the call is, or null.
///
/// Returns one of the following:
///
/// - The built call, when exactly one candidate is applicable, or exactly one
///   applicable candidate is left once the function has dropped each that another is
///   better than, and the type that is expected of the call cannot change the callee of
///   that candidate
/// - A pending call that holds the candidates that are left, when several are, or when
///   the one that is left has a generic argument that only the default types of the
///   arguments decide
/// - An error term, after a report, when no candidate is applicable, or when the
///   checker lacks what it needs in order to tell whether a candidate is applicable,
///   or which of several applicable candidates is better. When one candidate is closer
///   to being applicable than every other, the call reports what it reports when that
///   candidate is its only candidate.
/// - An error term without a report, when a diagnostic has already reported what keeps
///   the call from having a callee: an error that keeps the checker from telling
///   whether a candidate is applicable or which of several applicable candidates is
///   better, or an argument with an error where several candidates are applicable
///
PreparedTerm Checker::resolveCall(
    const CheckContext& context,
    const CSTTerm* term,
    UnownedStringSlice name,
    const List<CandidateOfCall>& candidates,
    const List<PreparedTerm>& arguments,
    const InstanceOfCall& instance,
    const CSTTryTerm* tryTerm)
{
    // We collect the applicable candidates, and note the candidates of which we cannot
    // tell whether they are applicable, and the closest of the candidates that are not
    // applicable, for the report of a call without an applicable one. The instance of
    // the call is not among its arguments, and does not help to choose: `buildCall`
    // passes it to the candidate that the call chooses.
    //
    List<ApplicableCandidate> applicableCandidates;
    ClosestInapplicableCandidates closestInapplicableCandidates;
    bool isAnyCandidateBlockedByError = false;
    const char* unsupportedConstruct = nullptr;
    for (const CandidateOfCall& candidate : candidates)
    {
        // The type that is expected of the call is not known yet. A candidate with a
        // generic parameter to which only that type could give a generic argument, as
        // `T` of `func make<T>() -> T`, is therefore not applicable here, and the
        // checker has no way to keep such a candidate until the type is known. A call
        // of such a function must state the generic argument.
        //
        JudgmentOfCandidate judgment = judgeCandidate(context, term, candidate, arguments, nullptr);
        switch (judgment.kind)
        {
        case JudgmentOfCandidate::Kind::Applicable:
            {
                ApplicableCandidate applicable;
                applicable.candidate = candidate;
                applicable.callee = judgment.callee;
                applicable.hasGenericArgumentFromDefaultTypes =
                    judgment.hasGenericArgumentFromDefaultTypes;
                applicableCandidates.add(applicable);
                break;
            }

        case JudgmentOfCandidate::Kind::NotApplicable:
            noteInapplicableCandidate(judgment, closestInapplicableCandidates);
            break;

        case JudgmentOfCandidate::Kind::BlockedByError:
            isAnyCandidateBlockedByError = true;
            break;

        // One report names what the checker lacks, so the first such candidate
        // gives the report its subject.
        //
        case JudgmentOfCandidate::Kind::NotSupported:
            if (!unsupportedConstruct)
                unsupportedConstruct = judgment.unsupportedConstruct;
            break;
        }
    }

    // A candidate of which we cannot tell whether it is applicable can be the one
    // that the language chooses, even over an applicable candidate, so a call with
    // such a candidate has no callee that we can name. When an error keeps us from
    // telling, a diagnostic has reported the error, and the call gets no report of
    // its own.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (isAnyCandidateBlockedByError)
        return makeErrorTerm(term);
    if (unsupportedConstruct)
    {
        diagnoseNotSupportedYet(context, unsupportedConstruct, range);
        return makeErrorTerm(term);
    }

    if (applicableCandidates.getCount() == 0)
    {
        // When one candidate is closer to being applicable than every other, we take it
        // to be the candidate that the code means, and report the call as we do when it
        // is the only candidate: with what the check of the call as a call of that
        // candidate has reported.
        //
        if (closestInapplicableCandidates.count == 1)
        {
            commitContentsOfUniverse(context, closestInapplicableCandidates.reportsOfCallOfFirst);
            return makeErrorTerm(term);
        }

        // Nothing says which of several candidates that are equally close the code
        // means, so one report says that no candidate is applicable.
        //
        StringBuilder argumentTypes;
        appendTypesOfArguments(context, argumentTypes, arguments);
        diagnose(
            context,
            Diagnostics::NoApplicableOverloadForNameWithArgs{
                .name = name,
                .args = argumentTypes.produceString(),
                .expr = range});
        return makeErrorTerm(term);
    }
    // One applicable candidate leaves nothing to choose, whatever the arguments are.
    //
    if (applicableCandidates.getCount() == 1)
    {
        return makeTermOfCallWithCandidatesLeft(
            context,
            term,
            name,
            applicableCandidates,
            arguments,
            instance,
            tryTerm);
    }

    // Several candidates are applicable. An argument with an error can be passed to
    // every parameter, so the candidates that are applicable to the call as it
    // stands need not be those that are applicable to the call that the code means.
    // A choice among them could then be one that the corrected call does not make,
    // and a report that follows from that choice would be false. The mistake of the
    // argument has been reported, so the call gets no callee and no report of its own.
    //
    if (doesAnyTermHaveError(arguments))
        return makeErrorTerm(term);

    // We drop each candidate that another applicable candidate is better than. When
    // exactly one candidate is left, each other candidate has lost a comparison, so a
    // comparison that we could not make changes nothing.
    //
    List<ApplicableCandidate> bestCandidates;
    ObstacleToComparison obstacle;
    appendBestCandidates(
        context,
        term,
        applicableCandidates,
        arguments.getCount(),
        bestCandidates,
        obstacle);
    if (bestCandidates.getCount() == 1)
    {
        return makeTermOfCallWithCandidatesLeft(
            context,
            term,
            name,
            bestCandidates,
            arguments,
            instance,
            tryTerm);
    }

    // When we could not compare two of the candidates, one of the several that are
    // left could be one that another is better than, so the call has no callee that
    // we can name. An error that kept us from comparing them has been reported, and
    // the call then gets no report of its own.
    //
    if (obstacle.isBlockedByError)
        return makeErrorTerm(term);
    if (obstacle.unsupportedConstruct)
    {
        diagnoseNotSupportedYet(context, obstacle.unsupportedConstruct, range);
        return makeErrorTerm(term);
    }

    // Several candidates that are left wait for the type that is expected of the call.
    //
    return makeTermOfCallWithCandidatesLeft(
        context,
        term,
        name,
        bestCandidates,
        arguments,
        instance,
        tryTerm);
}

PreparedTerm Checker::makeTermOfCallWithCandidatesLeft(
    const CheckContext& context,
    const CSTTerm* term,
    UnownedStringSlice name,
    const List<ApplicableCandidate>& candidatesLeft,
    const List<PreparedTerm>& arguments,
    const InstanceOfCall& instance,
    const CSTTryTerm* tryTerm)
{
    SLANG_ASSERT(candidatesLeft.getCount() != 0);

    // One candidate that is left is the callee of the call, unless the type that is
    // expected of the call can still decide one of its generic arguments.
    //
    if (candidatesLeft.getCount() == 1)
    {
        const ApplicableCandidate& candidate = candidatesLeft[0];
        if (!candidate.hasGenericArgumentFromDefaultTypes)
            return buildCall(context, term, candidate.callee, arguments, instance, tryTerm);
    }

    // Any other call waits for the type that is expected of it, unless one of its
    // arguments has an error. That type could then give the call a callee that the
    // corrected call does not have, and a report that follows from that callee would be
    // false. The mistake of the argument has been reported, so the call gets no callee
    // and no report of its own.
    //
    if (doesAnyTermHaveError(arguments))
        return makeErrorTerm(term);

    PreparedTerm pending;
    pending.kind = PreparedTerm::Kind::PendingCall;
    pending.syntax = term;
    pending.name = name;
    pending.applicableCandidates = candidatesLeft;
    pending.arguments = arguments;
    pending.instance = instance;
    pending.tryTerm = tryTerm;
    pending.calleeWithoutExpectedType =
        findCalleeWithoutExpectedType(context, candidatesLeft, arguments);
    pending.indexOfPendingCall = context.run->keptChecksOfPendingCalls.getCount();
    context.run->keptChecksOfPendingCalls.add(List<KeptCheckOfPendingCall>());

    // Several candidates wait for the type that is expected of the call, which decides
    // which of them the call calls, so we cannot say yet what the call reports.
    //
    if (candidatesLeft.getCount() != 1)
        return pending;

    // The call calls the one candidate that is left whatever is expected of it, and the
    // expected type can only change the generic arguments of that candidate. A judgment
    // does not see every mistake of a call: a call of a function that throws needs a
    // `try`, for one. Such a mistake does not depend on the generic arguments, so we
    // look for it now, by settling the call in a universe. A pending call that an outer
    // call takes as an argument is settled only in universes that the outer call
    // discards, and the mistake would otherwise be reported as a mistake of the outer
    // call.
    //
    // We commit the universe of a settling that reports an error, and the call is then
    // an error term. We discard any other universe: the call is settled or checked
    // again where the code uses it, and a warning of its settling is reported there.
    //
    Universe universe(context);
    settlePendingCall(context, pending);
    if (!universe.hasReportedError())
        return pending;
    universe.commit();
    return makeErrorTerm(term);
}

const Value* Checker::findCalleeWithoutExpectedType(
    const CheckContext& context,
    const List<ApplicableCandidate>& candidates,
    const List<PreparedTerm>& arguments)
{
    // The callee of an only candidate holds the generic arguments that the default
    // types of the arguments give it.
    //
    if (candidates.getCount() == 1)
        return candidates[0].callee;

    // Among several candidates, the defaults decide: the call calls the one whose
    // parameters have the default types of the arguments.
    //
    return findCandidateOfDefaultTypes(context, getCalleesOfCandidates(candidates), arguments);
}

bool Checker::checkArgumentCountOfCall(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* function,
    Index argumentCount)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);

    // The function takes one argument at most for each parameter that it declares.
    //
    const Index parameterCount = getLeafContent(function)->parameterScope->bindings.getCount();
    if (argumentCount > parameterCount)
    {
        diagnose(
            context,
            Diagnostics::TooManyArguments{
                .got = String(int64_t(argumentCount)),
                .expected = String(int64_t(parameterCount)),
                .location = range});
        return false;
    }

    // A call passes the default value of each parameter whose argument it leaves out,
    // so it must pass at least as many arguments as `getLeastArgumentCountOfCall`
    // gives.
    //
    const Index leastArgumentCount = getLeastArgumentCountOfCall(function);
    if (argumentCount < leastArgumentCount)
    {
        diagnose(
            context,
            Diagnostics::NotEnoughArguments{
                .got = String(int64_t(argumentCount)),
                .expected = String(int64_t(leastArgumentCount)),
                .location = range});
        return false;
    }
    return true;
}

JudgmentOfCandidate Checker::judgeCandidate(
    const CheckContext& context,
    const CSTTerm* term,
    const CandidateOfCall& candidate,
    const List<PreparedTerm>& arguments,
    const Value* expectedResultType)
{
    // The universe holds what the check of the call reports, so that the call can go on
    // to its other candidates whatever this one reports.
    //
    Universe universe(context);
    JudgmentOfCandidate judgment =
        judgeCandidateInUniverse(context, term, candidate, arguments, expectedResultType, universe);

    // What the check has reported says why the candidate is not applicable, and the
    // judgment keeps it, because it is a mistake of the call only when the call means
    // this candidate.
    //
    if (judgment.kind == JudgmentOfCandidate::Kind::NotApplicable)
    {
        judgment.reportsOfCall = universe.leaveAndTakeContents();
        return judgment;
    }

    // The check of an applicable candidate has reported no error. It can have reported
    // a warning, which the call reports again when it is built with the candidate, so
    // we discard the universe.
    //
    if (judgment.kind == JudgmentOfCandidate::Kind::Applicable)
        return judgment;

    // A check that could not tell whether the candidate is applicable has reported, at
    // most, an error that it met on the way, as the search for a witness reports an
    // extension that it cannot decide. Such an error is there whichever candidate the
    // call means, so its report stands.
    //
    universe.commit();
    return judgment;
}

JudgmentOfCandidate Checker::judgeCandidateInUniverse(
    const CheckContext& context,
    const CSTTerm* term,
    const CandidateOfCall& candidate,
    const List<PreparedTerm>& arguments,
    const Value* expectedResultType,
    const Universe& universe)
{
    // A candidate is a function or a constructor. A subscript can share its name with
    // other subscripts too, but it has no name by which a call could find it.
    //
    const DeclBinding* function = getBindingOfPath(candidate.reference);
    SLANG_ASSERT(isFunction(function));
    SLANG_ASSERT(universe.isCurrent());

    // The check has three steps, and the candidate is not applicable when it fails at
    // one of them. At each step, we report what the call reports when the candidate is
    // its only candidate.
    //
    // First, the call must pass a number of arguments that the candidate takes: it
    // declares a parameter for each argument of the call, and the call can leave out
    // the argument of each parameter that the candidate declares after those.
    //
    JudgmentOfCandidate judgment;
    judgment.kind = JudgmentOfCandidate::Kind::NotApplicable;
    judgment.failedStep = StepOfJudgingCandidate::ArgumentCount;
    const Index argumentCount = arguments.getCount();
    if (!checkArgumentCountOfCall(context, term, function, argumentCount))
        return judgment;

    // Second, the arguments must have types that the candidate takes, which has two
    // parts.
    //
    // A generic function must have its generic arguments. The types of the parameters
    // of a generic function depend on its generic arguments. The callee of a generic
    // function that the callee term leaves partially specialized is the function at the
    // generic arguments that the callee term states, at those that
    // `inferGenericArguments` finds for its other declared parameters, and at the
    // witness of each of its constraints for those generic arguments. The candidate has
    // no callee, and is not applicable, when the inference finds no generic argument
    // for one of those parameters, or when one of its constraints does not hold for the
    // generic arguments.
    //
    judgment.failedStep = StepOfJudgingCandidate::ArgumentTypes;
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const Value* callee = candidate.reference;
    if (const DeclRef<GenericDeclContent> generic = as<GenericDeclContent>(candidate.reference))
    {
        List<const Value*> declaredArguments;
        const OutcomeOfInference outcomeOfInference = inferGenericArguments(
            context,
            candidate.reference,
            makeConstArrayView(
                candidate.statedGenericArguments.getBuffer(),
                candidate.statedGenericArguments.getCount()),
            arguments,
            expectedResultType,
            declaredArguments,
            judgment.hasGenericArgumentFromDefaultTypes);
        switch (outcomeOfInference)
        {
        case OutcomeOfInference::Inferred:
            break;

        case OutcomeOfInference::NotApplicable:
            {
                StringBuilder argumentTypes;
                appendTypesOfArguments(context, argumentTypes, arguments);
                diagnose(
                    context,
                    Diagnostics::GenericArgumentInferenceFailed{
                        .args = argumentTypes.produceString(),
                        .location = range});
                return judgment;
            }

        case OutcomeOfInference::BlockedByError:
            judgment.kind = JudgmentOfCandidate::Kind::BlockedByError;
            return judgment;

        case OutcomeOfInference::FunctionBeyondInference:
            judgment.kind = JudgmentOfCandidate::Kind::NotSupported;
            judgment.unsupportedConstruct =
                "the inference of generic arguments for a function with a pack parameter "
                "or a `where` clause whose proposition is no conformance";
            return judgment;

        case OutcomeOfInference::NeedsDefaultValue:
            judgment.kind = JudgmentOfCandidate::Kind::NotSupported;
            judgment.unsupportedConstruct =
                "a call that leaves a generic parameter to its default value";
            return judgment;
        }

        const SpecializationOfGeneric specialization = specializeGenericAtArguments(
            context,
            generic,
            makeConstArrayView(declaredArguments.getBuffer(), declaredArguments.getCount()));
        switch (specialization.kind)
        {
        case SpecializationOfGeneric::Kind::Specialized:
            callee = specialization.reference;
            break;

        case SpecializationOfGeneric::Kind::LacksWitness:
            reportUnmetConstraint(context, specialization.unmetConstraint, range);
            return judgment;

        case SpecializationOfGeneric::Kind::BlockedByError:
            judgment.kind = JudgmentOfCandidate::Kind::BlockedByError;
            return judgment;

        case SpecializationOfGeneric::Kind::NotSupported:
            judgment.kind = JudgmentOfCandidate::Kind::NotSupported;
            judgment.unsupportedConstruct = specialization.unsupportedConstruct;
            return judgment;
        }
    }

    // Then, each argument must have a type that its parameter takes. We check every
    // argument, and do not stop at the first without such a type, so that each such
    // argument gets its report.
    //
    const Value* funcType = getTypeOfReference(context, callee);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    List<BodyNode*> argumentsOfTypes;
    for (Index i = 0; i < argumentCount; i++)
    {
        argumentsOfTypes.add(
            checkTypeOfArgument(context, arguments[i], getParamOfCallee(function, params, i)));
    }

    // The function returns as soon as a step has reported an error, so an error that
    // the universe holds here is one of an argument without such a type.
    //
    if (universe.hasReportedError())
        return judgment;

    // Third, each argument that a parameter takes as a place must denote a place that
    // allows what the candidate does to it. The two steps together pass each argument
    // as `passArgument` does.
    //
    judgment.failedStep = StepOfJudgingCandidate::ArgumentPlaces;
    for (Index i = 0; i < argumentCount; i++)
    {
        const ParamOfCallee param = getParamOfCallee(function, params, i);
        if (!doesPassingModeTakePlace(param.passingMode))
            continue;
        checkPlaceOfArgument(context, argumentsOfTypes[i], param);
    }
    if (universe.hasReportedError())
        return judgment;

    judgment.kind = JudgmentOfCandidate::Kind::Applicable;
    judgment.callee = callee;
    return judgment;
}

/// Get the reference to the function of `candidate`, a candidate of a call, as the
/// callee term of the call names it: the function at the generic arguments that the
/// callee term states, in which each declared parameter without a stated argument is
/// its own generic argument.
///
/// The result is of the kind `Specialized`, with the reference of the candidate itself,
/// for a function that the callee term does not leave partially specialized, and for
/// one for which it states no generic argument. The reference of such a candidate is
/// the reference to its generic declaration, for which `getTypeOfReference` gives the
/// type of the function in terms of its own generic parameters. For a partially
/// specialized function with stated arguments, the result is what
/// `specializeGenericAtArguments` gives for those generic arguments. A constraint of
/// the function that mentions only declared parameters without a stated argument has
/// its own witness parameter as its witness there.
///
SpecializationOfGeneric Checker::specializeCandidateAsCalleeTermNamesIt(
    const CheckContext& context,
    const CandidateOfCall& candidate)
{
    // A callee term that states no generic argument names the function by the reference
    // of the candidate itself.
    //
    const Index statedArgumentCount = candidate.statedGenericArguments.getCount();
    if (statedArgumentCount == 0)
    {
        SpecializationOfGeneric specialization;
        specialization.kind = SpecializationOfGeneric::Kind::Specialized;
        specialization.reference = candidate.reference;
        return specialization;
    }

    // Only a generic declaration takes generic arguments, so the reference of a
    // candidate with stated ones is the path to a generic declaration.
    //
    const DeclRef<GenericDeclContent> generic = cast<GenericDeclContent>(candidate.reference);
    const ConstArrayView<const DeclBinding*> declaredParameters =
        getDeclaredParamsOfGeneric(getContentOfPath(generic));
    List<const Value*> declaredArguments;
    for (const Value* statedArgument : candidate.statedGenericArguments)
        declaredArguments.add(statedArgument);
    for (Index i = statedArgumentCount; i < declaredParameters.getCount(); i++)
        declaredArguments.add(m_values.getDirectDeclRef(declaredParameters[i]));
    return specializeGenericAtArguments(
        context,
        generic,
        makeConstArrayView(declaredArguments.getBuffer(), declaredArguments.getCount()));
}

/// Judge whether `candidate` would be applicable to a call whose arguments have the
/// types of the first `parameterCount` parameters of `other`.
///
/// `candidate` and `other` must be candidates of the call `term`, which has
/// `parameterCount` arguments, that are both applicable to that call, and the function
/// type of neither may have an error.
///
/// The types of the parameters of `other` are those of the function as the callee term
/// names it, which `specializeCandidateAsCalleeTermNamesIt` gives. A generic parameter
/// whose generic argument the callee term states is that argument there. A generic
/// parameter of a partially specialized function whose generic argument the callee term
/// does not state is a type of its own there, or for a value parameter a compile-time
/// value of its own, which is the same as no other.
///
/// The judgment is of the kind `BlockedByError` or `NotSupported` only in two cases:
/// the checker cannot tell whether a constraint of `candidate` holds for the generic
/// arguments that those types imply, or `specializeCandidateAsCalleeTermNamesIt` gives
/// no reference for `other`.
///
JudgmentOfCandidate Checker::judgeCandidateAtParameterTypesOf(
    const CheckContext& context,
    const CSTTerm* term,
    const CandidateOfCall& candidate,
    const CandidateOfCall& other,
    Index parameterCount)
{
    // The parameter types of `other` are those of its reference as the callee term
    // names it. Without that reference, we cannot tell which of the two candidates is
    // better.
    //
    JudgmentOfCandidate judgmentWithoutTypes;
    const SpecializationOfGeneric otherAsCalleeTermNamesIt =
        specializeCandidateAsCalleeTermNamesIt(context, other);
    switch (otherAsCalleeTermNamesIt.kind)
    {
    case SpecializationOfGeneric::Kind::Specialized:
        break;

    // `other` is applicable to the call, so each of its constraints holds at the
    // generic arguments of the call. A constraint without a witness here therefore
    // mentions two declared parameters of `other`: one whose generic argument the
    // callee term states, and one that stands for itself here. Such a constraint holds
    // for some generic arguments of the parameter that stands for itself and not for
    // others, so no reference states the parameter types of `other` as the callee term
    // names them.
    //
    case SpecializationOfGeneric::Kind::LacksWitness:
        judgmentWithoutTypes.kind = JudgmentOfCandidate::Kind::NotSupported;
        judgmentWithoutTypes.unsupportedConstruct =
            "a choice among several applicable functions of which one has a constraint "
            "that mentions both a generic parameter whose argument the call states and "
            "one whose argument the call infers";
        return judgmentWithoutTypes;

    case SpecializationOfGeneric::Kind::BlockedByError:
        judgmentWithoutTypes.kind = JudgmentOfCandidate::Kind::BlockedByError;
        return judgmentWithoutTypes;

    case SpecializationOfGeneric::Kind::NotSupported:
        judgmentWithoutTypes.kind = JudgmentOfCandidate::Kind::NotSupported;
        judgmentWithoutTypes.unsupportedConstruct = otherAsCalleeTermNamesIt.unsupportedConstruct;
        return judgmentWithoutTypes;
    }

    // We describe an argument of the type of each parameter as a term, so that the
    // question is whether `candidate` is applicable to those terms. Each term refers to
    // a parameter of `other`, as the code of `other` names it, at the type that the
    // parameter has for the callee term. It is a place that allows every access, which
    // a parameter of any passing mode takes: the comparison is one of types, and the
    // passing modes take no part in it. The terms stand for no term of the source text,
    // so each has the term of the call as its syntax, at which the check of `candidate`
    // reports an argument that a parameter does not take.
    //
    const DeclBinding* function = getBindingOfPath(other.reference);
    const Value* funcType = getTypeOfReference(context, otherAsCalleeTermNamesIt.reference);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    const auto& bindingsOfParams = getLeafContent(function)->parameterScope->bindings;
    SLANG_ASSERT(params.getCount() >= parameterCount);
    SLANG_ASSERT(bindingsOfParams.getCount() >= parameterCount);

    List<PreparedTerm> argumentsOfParameterTypes;
    for (Index i = 0; i < parameterCount; i++)
    {
        BodyNode* parameter = createNode(BodyNodeClass::ValueExpr, term);
        parameter->value = m_values.getDirectDeclRef(bindingsOfParams[i]);
        parameter->classifier = getTypeOfFuncTypeParam(params[i]);
        parameter->isPlace = true;
        parameter->accesses = AccessSet(Access::Everything);
        argumentsOfParameterTypes.add(makeCheckedTerm(term, parameter));
    }

    // Only a constraint of `candidate` can keep us from telling whether `candidate`
    // is applicable to these arguments:
    //
    // - No argument and no parameter type has an error.
    // - `candidate` is applicable to the call, so when the checker infers generic
    //   arguments for it, each of its declared parameters has a generic argument that
    //   the callee term states, or stands in the type of one of its first
    //   `parameterCount` parameters. Each argument here has a type of its own, so a
    //   match of every argument gives every declared parameter of the second kind a
    //   generic argument, and none is left to a default value.
    // - Whether a constraint of `candidate` holds for those generic arguments can
    //   stay open: a nominal type among them can have a base with an error, and a
    //   statement of conformance that the checker does not read can be about one of
    //   them.
    //
    // A generic parameter of `other` that stands for itself in those types is a type
    // about which the `where` clauses of `other` hold, as they do for the code of
    // `other`. The call is not part of that code, so we state the parameter scope of
    // `other` in the context. Without it, a constraint that `other` states in a `where`
    // clause would count for less than one that it states after the name of a generic
    // parameter, which the search for a witness finds from any code.
    //
    CheckContext contextOfComparison = context;
    const DeclContent* contentOfOther = getContentOfPath(other.reference);
    if (contentOfOther->contentClass == DeclContentClass::Generic)
        contextOfComparison.parameterScopeWhoseWhereClausesHold = contentOfOther->parameterScope;
    return judgeCandidate(contextOfComparison, term, candidate, argumentsOfParameterTypes, nullptr);
}

/// Is `first` a better candidate than `second` for the call `term`, which has
/// `argumentCount` arguments? `first` and `second` must be candidates of the call that
/// are both applicable to it.
///
/// A candidate is better than another when it is less general: the other would be
/// applicable to arguments of the types of its parameters, and it would not be
/// applicable to arguments of the types of the parameters of the other.
/// `f(a: Int)` is better than `f<T>(a: T)`, because `f<T>` is applicable to an
/// argument of the type `Int`, and `f(a: Int)` is not applicable to an argument of
/// the type `T`, which is a type of its own in the comparison. A constraint makes a
/// candidate less general in the same way: `f<T : I>(a: T)` is better than
/// `f<U>(a: U)`, because `U` states no constraint, so `f<T : I>` is not applicable to
/// an argument of the type `U`.
///
/// The function answers `false` when the checker cannot tell whether one of the two
/// candidates is applicable to the parameter types of the other, and it then notes in
/// `ioObstacle` what kept the checker from telling.
///
bool Checker::isBetterCandidate(
    const CheckContext& context,
    const CSTTerm* term,
    const CandidateOfCall& first,
    const CandidateOfCall& second,
    Index argumentCount,
    ObstacleToComparison& ioObstacle)
{
    // An argument whose type has an error can be passed to every parameter, and a
    // parameter whose type has an error takes every argument, so a comparison with a
    // candidate whose function type has an error says nothing. Such a candidate is
    // neither better nor worse than another. Without this rule, three such candidates
    // could form a cycle, in which each is better than the next and the last is
    // better than the first, and every one of them would be dropped.
    //
    if (doesValueHaveError(getTypeOfReference(context, first.reference)))
        return false;
    if (doesValueHaveError(getTypeOfReference(context, second.reference)))
        return false;

    const JudgmentOfCandidate judgmentOfSecond =
        judgeCandidateAtParameterTypesOf(context, term, second, first, argumentCount);
    if (judgmentOfSecond.kind != JudgmentOfCandidate::Kind::Applicable)
    {
        noteObstacleToComparison(judgmentOfSecond, ioObstacle);
        return false;
    }
    const JudgmentOfCandidate judgmentOfFirst =
        judgeCandidateAtParameterTypesOf(context, term, first, second, argumentCount);
    noteObstacleToComparison(judgmentOfFirst, ioObstacle);
    return judgmentOfFirst.kind == JudgmentOfCandidate::Kind::NotApplicable;
}

/// Append to `outBestCandidates` the best candidates of `applicableCandidates` for the
/// call `term`, which has `argumentCount` arguments: each candidate that no other of
/// those candidates is better than, or every candidate when each of them has a better
/// one. The function appends at least one candidate when there is one.
///
/// The function sets `outObstacle` to what has kept it from comparing two of the
/// candidates, when something has. A candidate that it then appends could be one that
/// another candidate is better than, unless it appends one candidate only.
///
void Checker::appendBestCandidates(
    const CheckContext& context,
    const CSTTerm* term,
    const List<ApplicableCandidate>& applicableCandidates,
    Index argumentCount,
    List<ApplicableCandidate>& outBestCandidates,
    ObstacleToComparison& outObstacle)
{
    outObstacle = ObstacleToComparison();

    // We compare the candidates as the callee term names them, and not their
    // callees: the callee of `f<T>(a: T)` for the argument `1` is `f<Int>`, whose
    // parameter has the same type as that of `f(a: Int)`.
    //
    const Index countBefore = outBestCandidates.getCount();
    for (const ApplicableCandidate& applicable : applicableCandidates)
    {
        bool isAnotherBetter = false;
        for (const ApplicableCandidate& other : applicableCandidates)
        {
            const bool isOtherBetter = isBetterCandidate(
                context,
                term,
                other.candidate,
                applicable.candidate,
                argumentCount,
                outObstacle);
            if (isOtherBetter)
            {
                isAnotherBetter = true;
                break;
            }
        }
        if (!isAnotherBetter)
            outBestCandidates.add(applicable);
    }

    // Without the conversion from a parameter group to its element, some candidate has
    // no better one, because "better" has no cycle. The rest of this comment makes that
    // argument, and its last paragraph says what the conversion changes. A candidate is
    // applicable to the parameter types of another exactly when two things hold. The
    // types that it declares for its parameters match those types, with one generic
    // argument for each of its declared parameters whose argument the callee term does
    // not state: a type for a type parameter, and a compile-time value for a value
    // parameter. Each of its constraints has a witness at the generic arguments of the
    // match, where a type parameter of the other candidate has, as its witnesses, the
    // witness parameters of the constraints that the other candidate states: those
    // after the names of its type parameters, and those of its `where` clauses, which
    // `judgeCandidateAtParameterTypesOf` states to hold.
    //
    // A generic argument that the callee term states is the same value in every
    // comparison. A stuck call in a declared type decides nothing in a match: the
    // candidate is applicable only when its types at the generic arguments of the match
    // are the given types.
    //
    // The relation "is applicable to the parameter types of" is transitive. Let a
    // candidate A be applicable to the parameter types of a candidate B, and B to those
    // of a candidate C. The declared types of A match the types of B, which match the
    // types of C, so the declared types of A match the types of C. A witness that the
    // judgment of A at the types of B found is found again at the types of C, whichever
    // of three kinds it is:
    //
    // - A witness parameter of B has a witness at the types of C, because B is
    //   applicable to those types.
    // - A conformance that a nominal type declaration states is one stated proposition,
    //   and the proposition of the conformance at given generic arguments is the
    //   substitution of that one. The conformance therefore holds at the types of C as
    //   it does at the types of B.
    // - A conformance that a generic extension states holds at the generic arguments
    //   for which each constraint of the extension has a witness. The judgment of A at
    //   the types of B found those witnesses, and the reasoning of this list finds each
    //   of them again at the types of C.
    //
    // A search can also be unable to judge an extension at the types of C, as when the
    // chain of extension applications passes its limit there. A diagnostic then reports
    // what keeps the search from judging, and the comparison is one that we cannot
    // make.
    //
    // "Better" is the part of the relation that does not hold in both directions, which
    // then has no cycle. A comparison that we cannot make drops no candidate, so it
    // adds no cycle.
    //
    // The argument rests on a parameter taking only an argument of exactly its own
    // type. A parameter also takes a parameter group whose element has its type, and
    // the relation is not transitive then. Let `c` be the type `ConstantBuffer<Int>`,
    // and take the candidates `f<T>(a: ConstantBuffer<T>, b: T)`, `f(a: c, b: Int)` and
    // `f(a: ConstantBuffer<c>, b: Int)`. The first is applicable to the parameter types
    // of the second, and the second to those of the third, through the conversion. The
    // first is not applicable to the parameter types of the third, which ask for `T` to
    // be both `c` and `Int`. We have no argument that "better" has no cycle among such
    // candidates, so we do not rely on one: when each applicable candidate has a better
    // one, no candidate is best, and each of them is a best candidate, among which the
    // call is ambiguous.
    //
    if (outBestCandidates.getCount() != countBefore)
        return;
    for (const ApplicableCandidate& applicable : applicableCandidates)
        outBestCandidates.add(applicable);
}

/// Build the call `term` of the function of `callee` with the arguments `arguments`.
/// `instance` is the instance on which the callee is called when it takes one, and
/// gives no instance when the call gives none. `tryTerm` is the `try` term whose
/// operand the call is, or null when the call is the operand of no `try` term.
///
/// The callee must be applicable: each argument can be passed to the parameter that
/// takes it, and the call can leave out the argument of each parameter that the callee
/// declares after those parameters. The call passes the default value of each
/// parameter whose argument it leaves out.
///
/// Returns the call, or what `checkTryOfCall` makes of the call and of `tryTerm`, or
/// an error term in the following cases:
///
/// - The callee takes an instance, and the call gives no instance of the type that the
///   callee takes. `buildCall` reports the call.
/// - The callee changes its instance, and the instance that the call gives is no place
///   that allows that. `passInstanceOfCall` reports the call.
/// - The type of the instance that the callee takes has an error, which a diagnostic
///   has reported.
///
PreparedTerm Checker::buildCall(
    const CheckContext& context,
    const CSTTerm* term,
    const Value* callee,
    const List<PreparedTerm>& arguments,
    const InstanceOfCall& instance,
    const CSTTryTerm* tryTerm)
{
    // The callee is the reference to the function as the call reaches it, and the type
    // of the function there is its function type at the generic arguments of that
    // reference.
    //
    const DeclBinding* function = getBindingOfPath(callee);
    const Value* funcType = getTypeOfReference(context, callee);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    SLANG_ASSERT(params.getCount() >= arguments.getCount());

    const SourceRange range = getRangeOfNode(*context.tree, term);
    BodyNode* calleeExpr = createNode(BodyNodeClass::ValueExpr, term);
    calleeExpr->value = callee;
    calleeExpr->classifier = funcType;

    List<const BodyNode*> children;
    children.add(calleeExpr);

    // A function that is called on an instance takes the instance in its first
    // parameter, before the parameters that take the arguments. The call gives an
    // instance of the type that the function takes when it names the function through
    // an instance, or by its name alone in the body of a member of the same type, which
    // can be the function itself. It gives none when it names the function
    // through its type, as in `S.f()`, or in a body without an instance, and it gives
    // one of another type in the body of a member of a type that is nested in the type
    // of the function.
    //
    if (getInstanceSourceOfCallable(function) == InstanceSource::Receiver)
    {
        const Value* typeOfInstance = getTypeOfInstanceParamOfFuncType(funcType, function);
        if (doesValueHaveError(typeOfInstance))
            return makeErrorTerm(term);
        if (!doesInstanceOfCallHaveType(instance, typeOfInstance))
        {
            diagnose(
                context,
                Diagnostics::NoInstanceInScope{.name = function->name, .location = range});
            return makeErrorTerm(term);
        }
        const BodyNode* passedInstance = passInstanceOfCall(context, term, function, instance);
        if (!passedInstance)
            return makeErrorTerm(term);
        children.add(passedInstance);
    }

    for (Index i = 0; i < arguments.getCount(); i++)
    {
        children.add(passArgument(context, arguments[i], getParamOfCallee(function, params, i)));
    }

    // The call leaves out the arguments of the parameters that are left, and passes
    // the default value of each. For each of them, we add a `DefaultValue` node, which
    // names the parameter, whose `Initializer` fact is the expression of the default
    // value. We ask for that fact here, although the node does not hold it, so that a
    // default value that needs itself, as that of `func f(a: Int = f())` does, is
    // reported as a cycle: no code could evaluate it.
    //
    // A call that asks for a fact in progress closes such a cycle, and the report of
    // the cycle says what is wrong with the call. The call is an error term then, so
    // that no default value on the cycle holds a `DefaultValue` node that leads back to
    // itself.
    //
    const auto& parameters = getLeafContent(function)->parameterScope->bindings;
    for (Index i = arguments.getCount(); i < params.getCount(); i++)
    {
        const AnalysisResult initializer =
            requireFact(context.run, Analysis::Initializer, parameters[i]);
        if (isResultOfNodeFactInProgress(initializer))
            return makeErrorTerm(term);
        BodyNode* defaultValue = createNode(BodyNodeClass::DefaultValue, term);
        defaultValue->binding = parameters[i];
        defaultValue->classifier = getTypeOfFuncTypeParam(params[i]);
        children.add(defaultValue);
    }

    BodyNode* call = createNode(BodyNodeClass::Call, term);
    call->classifier = getResultTypeOfFuncType(funcType);
    setChildren(call, children);

    return checkTryOfCall(context, term, call, function, tryTerm);
}

/// Get the expression that passes `instance`, the instance of the call `term`, to
/// `function`, the callee of the call, which must be a function that is called on an
/// instance. `instance` must give an instance.
///
/// Returns null, after a report, when `function` changes its instance and `instance` is
/// no place that allows that.
///
BodyNode* Checker::passInstanceOfCall(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* function,
    const InstanceOfCall& instance)
{
    SLANG_ASSERT(instance.expr);

    // A function that only reads its instance takes the value of the instance, which a
    // place gives when it is read. Every place that the checker makes allows reading.
    //
    const PassingMode passingMode = getPassingModeOfInstanceOfFunction(function);
    if (!doesPassingModeTakePlace(passingMode))
        return readIfPlace(instance.expr);

    // A function that changes its instance takes the place of the instance, which must
    // allow the change, as the argument of an `inout` parameter must. A value that is
    // in no place, as the result of a call is, has nowhere to keep the change.
    //
    const Access::Enum neededAccess = getAccessThatPassingModeNeeds(passingMode);
    if (!doesInstanceOfCallAllowAccess(instance, neededAccess))
    {
        diagnose(
            context,
            Diagnostics::MutatingMethodOnImmutableValue{
                .methodName = function->name,
                .location = getRangeOfNode(*context.tree, term)});
        return nullptr;
    }
    return instance.expr;
}

/// Check that `call`, the `Call` that `buildCall` has built for the term `term`, is
/// the operand of a `try` term exactly when its callee throws. `function` is the
/// function that the call calls, and `tryTerm` is the `try` term whose operand the
/// call is, or null when the call is the operand of no `try` term.
///
/// Returns one of the following:
///
/// - The call, for a callee that does not throw. The function reports a `try` term
///   before such a call.
/// - The `Try` of the call, for a callee that throws and a `try` term
/// - An error term, after a report, for a callee that throws when there is no `try`
///   term, or when the thrown error has nowhere to go
///
/// The term that the function returns stands for the `try` term when there is one.
///
PreparedTerm Checker::checkTryOfCall(
    const CheckContext& context,
    const CSTTerm* term,
    BodyNode* call,
    const DeclBinding* function,
    const CSTTryTerm* tryTerm)
{
    const Value* typeOfThrownErrors = getErrorTypeOfFuncType(call->children[0]->classifier);
    if (!tryTerm)
    {
        if (!typeOfThrownErrors)
            return makeCheckedTerm(term, call);
        const SourceRange range = getRangeOfNode(*context.tree, term);
        diagnose(context, Diagnostics::MustUseTryClauseToCallAThrowFunc{.invoke = range});
        return makeErrorTerm(term);
    }

    // A `try` term before a call whose callee does not throw is a mistake that takes
    // nothing from the call, so we report the term and go on with the call.
    //
    const SourceRange rangeOfTry = getRangeOfNode(*context.tree, tryTerm);
    if (!typeOfThrownErrors)
    {
        diagnose(
            context,
            Diagnostics::TryInvokeCalleeShouldThrow{
                .callee = String(getNameOfFunctionForReport(function)),
                .expr = rangeOfTry});
        return makeCheckedTerm(tryTerm, call);
    }
    const bool hasDestination = checkDestinationOfThrownError(
        context,
        typeOfThrownErrors,
        OriginOfThrownError::Try,
        rangeOfTry);
    if (!hasDestination)
        return makeErrorTerm(tryTerm);

    BodyNode* tryExpr = createNode(BodyNodeClass::Try, tryTerm);
    tryExpr->classifier = call->classifier;
    setChild(tryExpr, call);
    return makeCheckedTerm(tryTerm, tryExpr);
}

bool Checker::checkDestinationOfThrownError(
    const CheckContext& context,
    const Value* typeOfThrownError,
    OriginOfThrownError origin,
    SourceRange range)
{
    // A diagnostic has reported a type that has an error, and we cannot tell where a
    // thrown error of the type that the code means would go.
    //
    if (doesValueHaveError(typeOfThrownError))
        return true;

    // A term of a signature, of a base or of a generic argument outside a body stands
    // in no statement and in no callable, so nothing takes an error that a `try` term
    // there lets through. A `throw` statement stands in a body.
    //
    if (!context.body)
    {
        SLANG_ASSERT(origin == OriginOfThrownError::Try);
        diagnose(context, Diagnostics::UncaughtTryCallInNonThrowFunc{.expr = range});
        return false;
    }

    // The innermost `do`-`catch` statement with a clause for the thrown error takes
    // it. A thrown error cannot leave a deferred statement, so in a deferred
    // statement only the `do`-`catch` statements of that statement can take it.
    //
    const BodyContext& body = *context.body;
    const Index countAroundDefer = body.innermostDefer.countOfDoCatchesAround;
    for (Index i = body.doCatchesAround.getCount() - 1; i >= countAroundDefer; i--)
    {
        const ThrownErrorsThatDoCatchTakes& thrownErrorsTaken = body.doCatchesAround[i];
        if (thrownErrorsTaken.takesEveryType)
            return true;
        if (thrownErrorsTaken.types.contains(typeOfThrownError))
            return true;
    }
    if (body.innermostDefer.exists)
    {
        if (origin == OriginOfThrownError::Throw)
            diagnose(context, Diagnostics::UncaughtThrowInsideDefer{.stmt = range});
        else
            diagnose(context, Diagnostics::UncaughtTryInsideDefer{.expr = range});
        return false;
    }

    // Any other thrown error goes to the caller of the callable, whose error type must
    // be the type of the thrown error. The initial value of a variable is code of no
    // callable, and has no error type.
    //
    if (!body.errorType)
    {
        if (origin == OriginOfThrownError::Throw)
            diagnose(context, Diagnostics::UncaughtThrowInNonThrowFunc{.stmt = range});
        else
            diagnose(context, Diagnostics::UncaughtTryCallInNonThrowFunc{.expr = range});
        return false;
    }
    if (doesValueHaveError(body.errorType))
        return true;
    if (body.errorType == typeOfThrownError)
        return true;

    StringBuilder textOfTypeOfThrownError;
    appendValue(textOfTypeOfThrownError, typeOfThrownError);
    StringBuilder textOfErrorTypeOfCallable;
    appendValue(textOfErrorTypeOfCallable, body.errorType);
    diagnose(
        context,
        Diagnostics::ThrowTypeIncompatibleWithErrorType{
            .throwType = textOfTypeOfThrownError.produceString(),
            .errorType = textOfErrorTypeOfCallable.produceString(),
            .expr = range});
    return false;
}

BodyNode* Checker::buildCallOfPendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* callee)
{
    // A built call is a term that is settled, and settling it gives its checked term.
    //
    return settleTerm(
        context,
        buildCall(
            context,
            pending.syntax,
            callee,
            pending.arguments,
            pending.instance,
            pending.tryTerm));
}

void Checker::reportAmbiguousPendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const List<const Value*>& callees)
{
    StringBuilder argumentTypes;
    appendTypesOfArguments(context, argumentTypes, pending.arguments);
    Diagnostics::AmbiguousOverloadForNameWithArgs diagnostic{
        .name = pending.name,
        .args = argumentTypes.produceString(),
        .expr = getRangeOfNode(*context.tree, pending.syntax)};
    for (const Value* callee : callees)
    {
        StringBuilder signature;
        appendValue(signature, getTypeOfReference(context, callee));
        diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
            .candidateSignature = signature.produceString(),
            .candidate = getRangeToReport(getBindingOfPath(callee))});
    }
    diagnose(context, diagnostic);
}

BodyNode* Checker::findKeptCheckOfPendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* expectedClassifier)
{
    SLANG_ASSERT(pending.kind == PreparedTerm::Kind::PendingCall);
    for (const KeptCheckOfPendingCall& check :
         context.run->keptChecksOfPendingCalls[pending.indexOfPendingCall])
    {
        if (check.expectedClassifier == expectedClassifier)
            return check.checkedTerm;
    }
    return nullptr;
}

void Checker::keepCheckOfPendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* expectedClassifier,
    BodyNode* checkedTerm)
{
    SLANG_ASSERT(pending.kind == PreparedTerm::Kind::PendingCall);
    KeptCheckOfPendingCall check;
    check.expectedClassifier = expectedClassifier;
    check.checkedTerm = checkedTerm;
    context.run->keptChecksOfPendingCalls[pending.indexOfPendingCall].add(check);
}

BodyNode* Checker::settlePendingCall(const CheckContext& context, const PreparedTerm& pending)
{
    if (BodyNode* kept = findKeptCheckOfPendingCall(context, pending, nullptr))
        return kept;

    // A settling that reports belongs to the universe in which it runs, so we keep its
    // checked term only when it reports nothing.
    //
    Universe universe(context);
    BodyNode* settled = settlePendingCallAnew(context, pending);
    const bool hasReported = universe.hasReported();
    universe.commit();
    if (!hasReported)
        keepCheckOfPendingCall(context, pending, nullptr, settled);
    return settled;
}

BodyNode* Checker::settlePendingCallAnew(const CheckContext& context, const PreparedTerm& pending)
{
    SLANG_ASSERT(pending.kind == PreparedTerm::Kind::PendingCall);

    // The defaults decide: the call calls the callee that they give it.
    //
    if (pending.calleeWithoutExpectedType)
        return buildCallOfPendingCall(context, pending, pending.calleeWithoutExpectedType);

    reportAmbiguousPendingCall(
        context,
        pending,
        getCalleesOfCandidates(pending.applicableCandidates));
    return createErrorExpr(pending.syntax);
}

const Value* Checker::getCalleeOfCandidateAtExpectedClassifier(
    const CheckContext& context,
    const PreparedTerm& pending,
    const ApplicableCandidate& candidate,
    const Value* expectedClassifier,
    bool& outIsBlockedByError)
{
    if (!candidate.hasGenericArgumentFromDefaultTypes)
        return candidate.callee;

    // The result of a call is a proper value, so only a proper type can be the result
    // type of the candidate. A classifier with an error, which a diagnostic has
    // reported, says nothing about the call.
    //
    if (doesValueHaveError(expectedClassifier))
        return candidate.callee;
    if (!ProperType::contains(expectedClassifier))
        return candidate.callee;

    const JudgmentOfCandidate judgment = judgeCandidate(
        context,
        pending.syntax,
        candidate.candidate,
        pending.arguments,
        expectedClassifier);
    switch (judgment.kind)
    {
    case JudgmentOfCandidate::Kind::Applicable:
        return judgment.callee;

    // The candidate need not be applicable at the generic arguments that the expected
    // type gives it: the type `Bool` that is expected of `1 + 2` is no type of numbers.
    // The expected type then decides nothing about the candidate, which keeps the
    // callee that the defaults give it.
    //
    case JudgmentOfCandidate::Kind::NotApplicable:
        return candidate.callee;

    // The judgment has reported the error that kept it from telling.
    //
    case JudgmentOfCandidate::Kind::BlockedByError:
        outIsBlockedByError = true;
        return candidate.callee;

    case JudgmentOfCandidate::Kind::NotSupported:
        diagnoseNotSupportedYet(
            context,
            judgment.unsupportedConstruct,
            getRangeOfNode(*context.tree, pending.syntax));
        outIsBlockedByError = true;
        return candidate.callee;
    }
    SLANG_UNREACHABLE("a judgment of a candidate has no kind");
}

BodyNode* Checker::checkPendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* expectedClassifier)
{
    if (BodyNode* kept = findKeptCheckOfPendingCall(context, pending, expectedClassifier))
        return kept;

    // A check that reports belongs to the universe in which it runs, so we keep its
    // checked term only when it reports nothing.
    //
    Universe universe(context);
    BodyNode* checkedTerm = checkPendingCallAnew(context, pending, expectedClassifier);
    const bool hasReported = universe.hasReported();
    universe.commit();
    if (!hasReported)
        keepCheckOfPendingCall(context, pending, expectedClassifier, checkedTerm);
    return checkedTerm;
}

BodyNode* Checker::checkPendingCallAnew(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* expectedClassifier)
{
    SLANG_ASSERT(pending.kind == PreparedTerm::Kind::PendingCall);

    // The expected classifier keeps the candidates whose result stands where it is
    // expected, each as the callee that it has when that classifier is expected of the
    // call.
    //
    List<const Value*> calleesOfExpectedType;
    bool isBlockedByError = false;
    for (const ApplicableCandidate& candidate : pending.applicableCandidates)
    {
        const Value* callee = getCalleeOfCandidateAtExpectedClassifier(
            context,
            pending,
            candidate,
            expectedClassifier,
            isBlockedByError);
        const Value* resultType = getResultTypeOfFuncType(getTypeOfReference(context, callee));
        if (doesImplicitConversionExist(findImplicitConversion(resultType, expectedClassifier)))
            calleesOfExpectedType.add(callee);
    }

    // A candidate of which we cannot tell which callee it has with the expected type
    // could be the one that the call means, so the call has no callee that we can name.
    // What kept us from telling has been reported, and the call gets no report of its
    // own.
    //
    if (isBlockedByError)
        return createErrorExpr(pending.syntax);

    // Where the expected classifier keeps no candidate, it decides nothing about the
    // call. The call is then what its defaults make it, and the subsumption rule
    // reports the type that it has.
    //
    if (calleesOfExpectedType.getCount() == 0)
        return coerceCheckedTerm(context, settlePendingCall(context, pending), expectedClassifier);

    // One callee that is kept is the callee of the call. Among several, the defaults
    // decide: the call takes the one whose parameters have the default types of the
    // arguments.
    //
    const Value* callee = calleesOfExpectedType[0];
    if (calleesOfExpectedType.getCount() != 1)
        callee = findCandidateOfDefaultTypes(context, calleesOfExpectedType, pending.arguments);
    if (!callee)
    {
        reportAmbiguousPendingCall(context, pending, calleesOfExpectedType);
        return createErrorExpr(pending.syntax);
    }
    return coerceCheckedTerm(
        context,
        buildCallOfPendingCall(context, pending, callee),
        expectedClassifier);
}

/// Get the number that `literal`, a term of the kind `Literal`, states.
///
static double getNumberOfLiteral(const PreparedTerm& literal)
{
    if (isValueOfClass(literal.value, ValueClass::FloatValue))
        return getNumberOfFloatValue(literal.value);

    // An `IntValue` holds the bits of the integer of a literal, which is never
    // negative.
    //
    return double(uint64_t(getIntegerOfIntValue(literal.value)));
}

/// Create the expression of the constant that the literal `literal` is at the type
/// `type`. The literal must be able to have that type, as `canLiteralHaveType` tells.
///
/// The function reports a literal that `getFloatingPointConstantOfLiteral` reports.
///
BodyNode* Checker::createExprOfLiteral(
    const CheckContext& context,
    const PreparedTerm& literal,
    const Value* type)
{
    SLANG_ASSERT(canLiteralHaveType(literal, type));
    const CSTLiteralTerm* term = as<CSTLiteralTerm>(literal.syntax);
    SLANG_ASSERT(term);

    BodyNode* expr = createNode(BodyNodeClass::ValueExpr, literal.syntax);
    expr->classifier = type;

    // Every type that a literal can have is a scalar type of the core module.
    //
    CoreType coreType = CoreType::Count;
    const bool isScalarType = tryGetScalarCoreTypeOfType(type, coreType);
    SLANG_ASSERT(isScalarType);
    SLANG_UNUSED(isScalarType);

    // Only an integer literal can have an integer type, and only one that holds its
    // integer, so the literal is the constant of that type for the same integer.
    //
    if (isIntegerSort(getSortOfScalarCoreType(coreType)))
    {
        expr->value = m_values.getIntValue(type, getIntegerOfIntValue(literal.value));
        return expr;
    }

    // A floating-point type need not hold the number of a literal that it takes.
    //
    expr->value =
        getFloatingPointConstantOfLiteral(context, term, getNumberOfLiteral(literal), coreType);
    return expr;
}

/// Get the constant of the floating-point scalar core type `coreType` that the literal
/// `term` is, where `number` is the number that the literal states, which is not
/// negative.
///
/// A number that is larger than every value of the type becomes an infinity, and a
/// number above zero that is closer to zero than every other value of the type becomes
/// zero. The function reports each of the two with a warning, as the legacy front end
/// does.
///
const Value* Checker::getFloatingPointConstantOfLiteral(
    const CheckContext& context,
    const CSTLiteralTerm* term,
    double number,
    CoreType coreType)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const Token& token = context.tree->tokenList->tokens[term->literal];
    const Value* type = getCoreType(coreType);
    if (number > getLargestNumberOfFloatingPointCoreType(coreType))
    {
        diagnose(
            context,
            Diagnostics::FloatLiteralUnrepresentable{
                .type = getNameOfCoreType(coreType),
                .literal = token.getSpelling(),
                .convertedValue = "infinity",
                .location = range});
        return m_values.getFloatValue(type, double(INFINITY));
    }
    if (isPositiveNumberTooSmallForType(number, coreType))
    {
        diagnose(
            context,
            Diagnostics::FloatLiteralTooSmall{
                .literal = token.getSpelling(),
                .type = getNameOfCoreType(coreType),
                .convertedValue = "0",
                .location = range});
        return m_values.getFloatValue(type, 0);
    }
    return m_values.getFloatValue(type, number);
}

} // namespace SlangRemastered
