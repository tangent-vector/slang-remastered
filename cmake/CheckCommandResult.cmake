# CheckCommandResult.cmake
#
# This script runs a command and checks its result, which is the code that the command
# exits with together with its output. The script fails unless the command exits with an
# expected code and writes output that an expected regular expression matches.
#
# A CTest test uses this script when it has to check both facts, because CTest checks only
# one of them for a test: a test that sets `PASS_REGULAR_EXPRESSION` passes whenever its
# output matches, whatever its exit code is.
#
# A test runs the script as follows:
#
#     cmake -DEXPECTED_EXIT_CODE=<code> -DEXPECTED_OUTPUT_REGEX=<regex>
#         -P CheckCommandResult.cmake -- <program> [<argument>...]
#
# The script requires both variables:
#
# - `EXPECTED_EXIT_CODE` is the code that the command must exit with.
# - `EXPECTED_OUTPUT_REGEX` is a CMake regular expression that must match some part of the
#   output of the command.
#
# The output of the command is everything that the command wrote to standard output and to
# standard error, without trailing whitespace. In a CMake regular expression, `^` and `$`
# match only at the two ends of the whole text. An expression of the form `^text$`, in which
# nothing in `text` can match a line break, therefore matches only when the whole output is
# one line.
#
# The script keeps the command in a CMake list, so neither the program nor an argument may
# be empty or contain a semicolon.
#

if(NOT DEFINED EXPECTED_EXIT_CODE)
    message(FATAL_ERROR "EXPECTED_EXIT_CODE must be defined")
endif()

if(NOT DEFINED EXPECTED_OUTPUT_REGEX)
    message(FATAL_ERROR "EXPECTED_OUTPUT_REGEX must be defined")
endif()

# CMake gives a script its whole command line as `CMAKE_ARGV0`, `CMAKE_ARGV1`, and so on,
# and leaves the arguments that follow `--` for the script to interpret. Those arguments
# are the command that we run.
set(command)
set(found_separator FALSE)
math(EXPR last_argument_index "${CMAKE_ARGC} - 1")
foreach(argument_index RANGE ${last_argument_index})
    set(argument "${CMAKE_ARGV${argument_index}}")
    if(NOT found_separator)
        if(argument STREQUAL "--")
            set(found_separator TRUE)
        endif()
        continue()
    endif()

    # CMake splits an argument at a semicolon when we append the argument to the list, and
    # drops an empty element when it expands the list into the arguments of `COMMAND`. With
    # such an argument we would run a different command from the one that we were given.
    if(argument STREQUAL "")
        message(FATAL_ERROR "The command to run has an empty argument")
    endif()
    if(argument MATCHES ";")
        message(
            FATAL_ERROR
            "The command to run has an argument with a semicolon: ${argument}"
        )
    endif()

    list(APPEND command "${argument}")
endforeach()

list(LENGTH command command_length)
if(command_length EQUAL 0)
    message(FATAL_ERROR "A command to run must follow `--`")
endif()

list(JOIN command " " command_text)

# We capture standard output and standard error into one variable, so that we match the
# regular expression against both streams, merged in the order in which the command wrote
# to them. `OUTPUT_STRIP_TRAILING_WHITESPACE` applies to the merged text.
execute_process(
    COMMAND ${command}
    RESULT_VARIABLE exit_code_or_failure
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# When CMake cannot start the command, or the command ends abnormally, CMake gives us a
# description of what happened in place of an exit code, and we report it as such.
if(NOT exit_code_or_failure MATCHES "^-?[0-9]+$")
    message(
        FATAL_ERROR
        "`${command_text}` did not exit normally: ${exit_code_or_failure}"
    )
endif()

if(NOT exit_code_or_failure EQUAL EXPECTED_EXIT_CODE)
    message(
        FATAL_ERROR
        "`${command_text}` exited with code ${exit_code_or_failure}, where ${EXPECTED_EXIT_CODE} was expected. Its output was:\n${output}"
    )
endif()

if(NOT output MATCHES "${EXPECTED_OUTPUT_REGEX}")
    message(
        FATAL_ERROR
        "The output of `${command_text}` does not match `${EXPECTED_OUTPUT_REGEX}`. Its output was:\n${output}"
    )
endif()
