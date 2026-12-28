#pragma once

namespace Slang
{

struct IRInst;
struct IRModule;

// The logical binary operators, such as AND and OR, take operands of Boolean type.
// If an operand has an integer type, as an example, we need to explicitly cast it to `bool`.
// Also the result type of a logical operator should be a Boolean type.
void legalizeLogicalAndOr(IRInst* inst);
void legalizeLogicalAndOr(IRModule* module);

} // namespace Slang
