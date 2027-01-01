// slang-remastered-front-end.h
#pragma once

///
/// This file declares the service of the remastered front end that names it. `front-end.md`
/// describes the front end, and says which headers declare its other services.
///
/// The declarations of the front end are in the namespace `SlangRemastered`, and not in
/// `Slang`. `front-end.md` gives the reason.
///

namespace SlangRemastered
{

/// Get the name that identifies the remastered front end.
///
/// Returns the string `remastered`, which has static storage duration.
///
const char* getFrontEndName();

} // namespace SlangRemastered
