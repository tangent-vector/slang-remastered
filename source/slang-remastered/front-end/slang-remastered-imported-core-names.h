// slang-remastered-imported-core-names.h
#pragma once

///
/// This file is one of the three imported-names headers of the remastered front end:
/// the only files of the front end that may hold the text `Slang::`. It imports, into
/// the namespace `SlangRemastered`, the names of `source/core/` that files of the front
/// end write:
///
/// - Integer types
/// - Strings
/// - Containers
/// - Hashing
/// - Memory arenas
/// - The integer arithmetic that flags a result which is undefined or depends on the
///   target
/// - The function that moves a value
///
/// `front-end.md` describes the imported-names headers.
///

#include "core/slang-array-view.h"
#include "core/slang-common.h"
#include "core/slang-dictionary.h"
#include "core/slang-hash.h"
#include "core/slang-list.h"
#include "core/slang-math-int-ops.h"
#include "core/slang-memory-arena.h"
#include "core/slang-string.h"

namespace SlangRemastered
{

using Slang::_Move;
using Slang::Char32;
using Slang::combineHash;
using Slang::ConstArrayView;
using Slang::Dictionary;
using Slang::HashCode64;
using Slang::Index;
using Slang::List;
using Slang::makeConstArrayView;
using Slang::MathIntOps;
using Slang::MathIntResult;
using Slang::MathIntType;
using Slang::MathIntValue;
using Slang::MemoryArena;
using Slang::String;
using Slang::StringBuilder;
using Slang::UnownedStringSlice;

} // namespace SlangRemastered
