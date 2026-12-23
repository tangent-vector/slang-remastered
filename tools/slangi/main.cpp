// main.cpp

/// This file implements `slangi`, a tool that compiles a Slang program for the machine that the
/// tool runs on, and then runs the program in the process of the tool.
///
/// The name `slangi` stands for "Slang interpreter". The tool does not interpret a program,
/// though: it runs the machine code that the Slang compiler emits for the program.
///
/// The command line names a source file. The entry point is `main` unless `-entry` names another.
/// The arguments of the program are the file name and the arguments that follow it on the
/// command line, so the program receives the file name as its first argument, as a C program
/// receives its own name. The program prints to the standard output stream of `slangi`.
///
/// Unless the program ends the process itself, as a program that crashes does, the exit code of
/// `slangi` is one of the following:
///
/// - `0` when the program has run to its end, and when `slangi` has printed its usage text
///   because the command line names no file or has the option `-help`
/// - `1` when the program could not be compiled or could not be called
/// - `-1` (`255` on Linux and macOS) when `slangi` does not know an option of the command line
///
/// The value that the entry point returns does not affect the exit code.
///

//
// # How `slangi` Runs a Program
//
// `slangi` runs a program as machine code that the compiler emits through LLVM, because LLVM
// host is the one target for host code that the design of the fork keeps
// (`docs/remastered/README.md`, "The Reduced Back End").
//
// `main` reads the command line and calls `compileAndRun`, which does the rest in four steps:
//
// - It has the Slang compiler load the file as a module, and find the entry point in it.
// - It checks that the signature of the entry point is one that `slangi` supports
//   (`tryGetSupportedEntryPointSignatureKind`).
// - It has the compiler emit machine code for the entry point into the memory of the process.
// - It calls that machine code as a C function (`callEntryPoint`).
//
// The section "Calling the Entry Point" holds the declarations that the second and the fourth
// step use. The section "Printing" describes what we do so that the lines that a program
// prints leave the process in the order in which the program printed them.
//

#include "core/slang-basic.h"
#include "core/slang-io.h"
#include "slang-com-ptr.h"
#include "slang.h"

#include <stdarg.h>
#include <stdio.h>

using namespace Slang;
using namespace slang;

void printUsage()
{
    printf("Slang Interpreter (Experimental)\n");
    printf("Compile and run Slang code.\n");
    printf("Usage: slangi [options] <filename>\n");
    printf("Options:\n");
    printf("  -entry <name>   Specify the entry point function name to run. (default: main)\n");
    printf("  -help           Show this help message\n");
}

void maybePrintDiagnostic(const ComPtr<slang::IBlob>& diagnosticBlob)
{
    if (diagnosticBlob)
    {
        const char* diagText = (const char*)diagnosticBlob->getBufferPointer();
        fprintf(stderr, "%s\n", diagText);
    }
}

//
// ## Calling the Entry Point
//
// The machine code of an entry point follows the C calling convention of the machine, so we
// call it through a C function pointer. The type of that pointer has to agree with the
// signature of the entry point, which is its parameter list together with its result type, and
// C++ cannot form a function pointer type at run time. We therefore call only an entry point
// whose signature meets both of the following conditions:
//
// - The entry point declares no parameters, or it declares the two parameters that C gives
//   `main`: an `int` and a pointer, as in `(int argc, NativeString* argv)`, neither of them
//   `out` or `inout`. The two parameters receive the count of the arguments of the program
//   and a pointer to the first of them. Each argument is a C string, as a `NativeString` is.
// - The result type of the entry point is `int`, as C requires of `main`, or `void`.
//
// The two alternatives of each condition make four kinds of signature, and each kind has a
// function pointer type of its own.
//

using VoidEntryPoint = void (*)();
using IntEntryPoint = int32_t (*)();
using VoidEntryPointWithProgramArguments = void (*)(int32_t, const char* const*);
using IntEntryPointWithProgramArguments = int32_t (*)(int32_t, const char* const*);

/// A kind of signature that `slangi` supports for an entry point: one of the four kinds.
///
struct SupportedEntryPointSignatureKind
{
    /// Whether the entry point declares the two parameters that receive the arguments of the
    /// program, as opposed to no parameters.
    ///
    bool takesProgramArguments = false;

    /// Whether the result type of the entry point is `int`, as opposed to `void`.
    ///
    bool returnsInt = false;
};

/// Is `type` the Slang type `int`?
///
static bool isIntType(slang::TypeReflection* type)
{
    if (type->getKind() != slang::TypeReflection::Kind::Scalar)
        return false;
    return type->getScalarType() == slang::TypeReflection::ScalarType::Int32;
}

/// Is `type` the Slang type `void`?
///
static bool isVoidType(slang::TypeReflection* type)
{
    if (type->getKind() != slang::TypeReflection::Kind::Scalar)
        return false;
    return type->getScalarType() == slang::TypeReflection::ScalarType::Void;
}

/// Is `type` a Slang pointer type?
///
static bool isPointerType(slang::TypeReflection* type)
{
    return type->getKind() == slang::TypeReflection::Kind::Pointer;
}

/// Does `parameter` have the modifier `out` or `inout`?
///
static bool isOutOrInOutParameter(slang::VariableReflection* parameter)
{
    if (parameter->findModifier(slang::Modifier::Out))
        return true;
    if (parameter->findModifier(slang::Modifier::InOut))
        return true;
    return false;
}

/// Get the kind of signature that `entryPointFunction` has, if it is one that `slangi` supports.
///
/// Returns false, and leaves `outSignatureKind` as it is, for any other signature, with one
/// exception. The function cannot see that the compiler passes a parameter as an immutable
/// borrow, as the compiler does for the modifiers `__borrow`, `__constref` and `payload`, so
/// it treats such a parameter as one that has no modifier. When it returns true for an entry
/// point that has such a parameter, `slangi` calls that entry point with the wrong arguments.
///
static bool tryGetSupportedEntryPointSignatureKind(
    slang::FunctionReflection* entryPointFunction,
    SupportedEntryPointSignatureKind& outSignatureKind)
{
    SupportedEntryPointSignatureKind signatureKind;

    auto resultType = entryPointFunction->getReturnType();
    signatureKind.returnsInt = isIntType(resultType);
    if (!signatureKind.returnsInt && !isVoidType(resultType))
        return false;

    switch (entryPointFunction->getParameterCount())
    {
    case 0:
        break;

    case 2:
        {
            // The machine code of an entry point receives an `out` or `inout` parameter as a
            // pointer to the value, and not as the value, so we reject such a parameter
            // whatever its type is.
            //
            // The machine code also receives a parameter that is an immutable borrow as a
            // pointer, and a program that reads it crashes. We cannot reject such a parameter:
            // `slang::Modifier` has no identifier for `__borrow`, `__constref` or `payload`.
            //
            // An entry point with a parameter that the compiler passes by reference, as it does
            // for `__ref`, does not reach this function: the compiler rejects such an entry point.
            //
            auto countParameter = entryPointFunction->getParameterByIndex(0);
            if (isOutOrInOutParameter(countParameter))
                return false;
            if (!isIntType(countParameter->getType()))
                return false;

            auto argumentsParameter = entryPointFunction->getParameterByIndex(1);
            if (isOutOrInOutParameter(argumentsParameter))
                return false;

            // We check that the second parameter is a pointer, and not what it points to: the
            // C calling convention passes every pointer in the same way, so the call does not
            // depend on what the parameter points to.
            //
            if (!isPointerType(argumentsParameter->getType()))
                return false;

            signatureKind.takesProgramArguments = true;
            break;
        }

    default:
        return false;
    }

    outSignatureKind = signatureKind;
    return true;
}

/// Call `function`, the machine code of an entry point whose signature is of the kind
/// `signatureKind`.
///
/// `programArgumentCount` and `programArguments` are the arguments of the program, which the
/// entry point receives if it declares parameters for them.
///
static void callEntryPoint(
    SlangFuncPtr function,
    SupportedEntryPointSignatureKind signatureKind,
    int programArgumentCount,
    const char* const* programArguments)
{
    // We discard a result of type `int`. If the exit code of `slangi` carried that result, a
    // program that returns 1 would look like a program that could not be compiled.
    //
    if (signatureKind.takesProgramArguments)
    {
        if (signatureKind.returnsInt)
            ((IntEntryPointWithProgramArguments)function)(programArgumentCount, programArguments);
        else
            ((VoidEntryPointWithProgramArguments)function)(programArgumentCount, programArguments);
    }
    else
    {
        if (signatureKind.returnsInt)
            ((IntEntryPoint)function)();
        else
            ((VoidEntryPoint)function)();
    }
}

//
// ## Printing
//
// The machine code of a program prints by calling the C functions `printf`, `puts` and
// `putchar`. The Slang compiler emits a call of the C function `printf` for a call of the Slang
// function `printf`, and LLVM replaces some of those calls with calls of the other two. LLVM
// binds the three names when we look up the entry point in the machine code. On Windows it
// looks for each name among the functions that the executable of the process exports, and
// then in the libraries that the process has loaded.
//
// Left to that search, LLVM binds `puts` and `putchar` to `ucrtbase.dll`, and `printf` to the
// older `msvcrt.dll`: `ucrtbase.dll` exports no `printf`, because the headers of that library
// define `printf` as an inline function. `msvcrt.dll` is in the process because libraries of
// Windows load it. Each of the two C runtime libraries has a buffer of its own for the
// standard output stream, so the lines that a program prints can leave the process in a
// different order from the order in which the program printed them.
//
// We therefore export the three functions from the `slangi` executable itself, where the
// search finds them first. Each exported function forwards to the C runtime library that
// `slangi` links, so that everything that the program prints goes through one buffer.
//
// We export a function with a directive to Microsoft's linker, so we define the exports only
// when the compiler defines `_MSC_VER`, and any other Windows build lacks them. A process
// on Linux or macOS ordinarily holds one C runtime library, to which all three names bind.
//
// TODO: Move this remedy into `slang-llvm`, which sets up the search, so that it covers every
// application that runs machine code from the compiler. The remedy is in `slangi` because the
// default build takes `slang-llvm` as a prebuilt binary (`SLANG_SLANG_LLVM_FLAVOR`), which a
// change to the source of `slang-llvm` does not reach.
//

#if defined(_MSC_VER)

// The headers of the C runtime library declare `printf`, `puts` and `putchar` themselves, so we
// cannot define functions with those names. We define the functions under other names, and
// have the linker export each one under the name that the machine code calls.
//

extern "C" int slangiPrintf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    int result = vprintf(format, args);
    va_end(args);
    return result;
}

extern "C" int slangiPuts(const char* string)
{
    return puts(string);
}

extern "C" int slangiPutchar(int character)
{
    return putchar(character);
}

// The linker looks for each of our functions by its symbol name, which is the name that the
// function has in the object file. For 32-bit x86, the symbol name of a C function is an
// underscore followed by the name of the function.
//
#if SLANG_PROCESSOR_X86
#define SLANG_C_SYMBOL_NAME(functionName) "_" functionName
#else
#define SLANG_C_SYMBOL_NAME(functionName) functionName
#endif

#pragma comment(linker, "/EXPORT:printf=" SLANG_C_SYMBOL_NAME("slangiPrintf"))
#pragma comment(linker, "/EXPORT:puts=" SLANG_C_SYMBOL_NAME("slangiPuts"))
#pragma comment(linker, "/EXPORT:putchar=" SLANG_C_SYMBOL_NAME("slangiPutchar"))

#endif

//
// ## Compiling and Running
//
// `compileAndRun` carries out the four steps of a run, in the order in which the section
// "How `slangi` Runs a Program" lists them.
//

/// Compile the program in the file `fileName`, and call its entry point `entryPointName`.
///
/// The function finds the entry point as an entry point of the stage `dispatch`, which is the
/// stage of a function that an application calls directly. `programArgumentCount` and
/// `programArguments` are the arguments of the program, and they begin with the file name.
///
/// Returns `SLANG_OK` when the entry point has been called and has returned, whatever it
/// returned. Returns a failure when the program could not be compiled or the entry point could
/// not be called, and in those two cases prints the diagnostics of the compiler, or a message
/// of its own, to the standard error stream. Returns a failure without a message when the
/// compiler cannot create a session.
///
SlangResult compileAndRun(
    UnownedStringSlice fileName,
    const char* entryPointName,
    int programArgumentCount,
    const char* const* programArguments)
{
    ComPtr<slang::IGlobalSession> globalSession;
    SLANG_RETURN_ON_FAIL(slang_createGlobalSession(SLANG_API_VERSION, globalSession.writeRef()));

    // The compiler can emit machine code for `SLANG_HOST_HOST_CALLABLE` through LLVM or through
    // a C++ compiler, and we ask for LLVM, as the section "How `slangi` Runs a Program" explains.
    // We also ask the compiler to validate the code that it emits, which makes the compile fail
    // when the verifier of LLVM rejects the LLVM module. Without that option the compiler only
    // prints the message of the verifier, and we would go on to call machine code that LLVM made
    // from a module that it considers malformed.
    //
    slang::CompilerOptionEntry targetOptions[2];
    targetOptions[0].name = slang::CompilerOptionName::EmitCPUMethod;
    targetOptions[0].value.intValue0 = SLANG_EMIT_CPU_VIA_LLVM;
    targetOptions[1].name = slang::CompilerOptionName::ValidateWithDownstreamCompiler;
    targetOptions[1].value.intValue0 = 1;

    slang::TargetDesc targetDesc = {};
    targetDesc.format = SLANG_HOST_HOST_CALLABLE;
    targetDesc.compilerOptionEntries = targetOptions;
    targetDesc.compilerOptionEntryCount = SLANG_COUNT_OF(targetOptions);
    slang::SessionDesc sessionDesc = {};
    sessionDesc.targetCount = 1;
    sessionDesc.targets = &targetDesc;
    sessionDesc.compilerOptionEntryCount = 0;
    String pathName = Path::getParentDirectory(fileName);
    String moduleName = Path::getFileNameWithoutExt(fileName);
    const char* searchPaths[] = {pathName.getBuffer()};
    if (pathName.getLength())
    {
        sessionDesc.searchPathCount = 1;
        sessionDesc.searchPaths = searchPaths;
    }
    ComPtr<slang::ISession> session;
    SLANG_RETURN_ON_FAIL(globalSession->createSession(sessionDesc, session.writeRef()));

    ComPtr<slang::IBlob> diagnosticBlob;
    auto module = session->loadModule(moduleName.getBuffer(), diagnosticBlob.writeRef());
    if (!module)
    {
        maybePrintDiagnostic(diagnosticBlob);
        return SLANG_FAIL;
    }
    ComPtr<slang::IEntryPoint> entryPoint;
    if (SLANG_FAILED(module->findAndCheckEntryPoint(
            entryPointName,
            SLANG_STAGE_DISPATCH,
            entryPoint.writeRef(),
            diagnosticBlob.writeRef())))
    {
        maybePrintDiagnostic(diagnosticBlob);
        return SLANG_FAIL;
    }

    // We check the signature of the entry point before we ask for machine code, so that the
    // compiler emits no machine code for an entry point that we cannot call.
    //
    SupportedEntryPointSignatureKind signatureKind;
    if (!tryGetSupportedEntryPointSignatureKind(entryPoint->getFunctionReflection(), signatureKind))
    {
        fprintf(
            stderr,
            "slangi cannot call '%s': it can call only an entry point that declares no "
            "parameters, or an 'int' parameter and a pointer parameter, neither of them 'out' "
            "or 'inout', and whose result type is 'void' or 'int'.\n",
            entryPointName);
        return SLANG_FAIL;
    }

    ComPtr<slang::IComponentType> compositeComponent;
    slang::IComponentType* components[] = {module, entryPoint.get()};
    if (SLANG_FAILED(session->createCompositeComponentType(
            components,
            2,
            compositeComponent.writeRef(),
            diagnosticBlob.writeRef())))
    {
        maybePrintDiagnostic(diagnosticBlob);
        return SLANG_FAIL;
    }

    ComPtr<slang::IComponentType> linkedProgram;
    if (SLANG_FAILED(compositeComponent->link(linkedProgram.writeRef(), diagnosticBlob.writeRef())))
    {
        maybePrintDiagnostic(diagnosticBlob);
        return SLANG_FAIL;
    }

    // The compiler returns the machine code as a library in the memory of the process. The
    // linked program has one entry point and the session has one target, so both indices are 0.
    //
    ComPtr<ISlangSharedLibrary> library;
    if (SLANG_FAILED(
            linkedProgram
                ->getEntryPointHostCallable(0, 0, library.writeRef(), diagnosticBlob.writeRef())))
    {
        maybePrintDiagnostic(diagnosticBlob);
        return SLANG_FAIL;
    }

    // The compiler defines the machine code of an entry point of the stage `dispatch` under the
    // name of the entry point. LLVM binds the names of the functions that the machine code
    // calls when we look that name up, so the lookup fails for a program that calls a function
    // that nothing in the process defines. LLVM then prints, to the standard error stream, the
    // names that it could not bind.
    //
    auto function = library->findFuncByName(entryPointName);
    if (!function)
    {
        fprintf(stderr, "slangi cannot look up '%s' in the machine code.\n", entryPointName);
        return SLANG_FAIL;
    }

    callEntryPoint(function, signatureKind, programArgumentCount, programArguments);
    return SLANG_OK;
}

int main(int argc, const char* const* argv)
{
    String entryPointName = toSlice("main");
    UnownedStringSlice fileName;
    int innerArgIndex = 0;
    if (argc < 2)
    {
        printUsage();
        return 0;
    }
    for (auto i = 1; i < argc; i++)
    {
        auto arg = UnownedStringSlice(argv[i]);
        if (arg == "-entry")
        {
            entryPointName = UnownedStringSlice(argv[++i]);
        }
        else if (arg == "-help" || arg == "--help")
        {
            printUsage();
            return 0;
        }
        else if (arg.startsWith("-"))
        {
            fprintf(stderr, "Unknown option: %s\n", arg.begin());
            printUsage();
            return -1;
        }
        else
        {
            fileName = arg;
            innerArgIndex = i;
            break;
        }
    }
    if (!fileName.getLength())
    {
        printUsage();
        return 0;
    }

    // The arguments of the program begin with the file name, which is at `innerArgIndex`.
    //
    auto result = compileAndRun(
        fileName,
        entryPointName.getBuffer(),
        argc - innerArgIndex,
        argv + innerArgIndex);
    slang::shutdown();
    return SLANG_SUCCEEDED(result) ? 0 : 1;
}
