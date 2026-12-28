#pragma once

#include "slang/ir/slang-ir.h"
#include "slang/slang-compiler.h"

namespace Slang
{

/// Replace each store through an image subscript, whether to the whole texel as in
/// `image[coord] = value` or to some of its components, with an `ImageStore` to the image.
///
void legalizeImageSubscript(IRModule* module);
} // namespace Slang
