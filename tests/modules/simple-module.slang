// simple-module.slang
// A simple module that exports a function for testing module import

module simple_module;

// Include implementation file (TestFunction is defined here)
include "simple-module-impl";

// TestFunctionB is defined directly in this file
[noinline]
public func TestFunctionB(x : int) -> int
{
    return x + 200;
}
