//TEST:SIMPLE: -no-codegen

// `unsigned` and `signed` remain ordinary identifiers in Slang input.
struct unsigned
{}

struct signed
{}

param int : unsigned;
param value : signed;
