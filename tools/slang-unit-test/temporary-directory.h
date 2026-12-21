// temporary-directory.h
//
// Support for the unit tests that need a directory of their own for files.

#pragma once

#include "core/slang-io.h"
#include "core/slang-string.h"
#include "unit-test/slang-unit-test.h"

namespace SlangUnitTest
{

/// A temporary directory that exists for as long as this object does.
///
class TemporaryDirectory
{
public:
    /// Create the temporary directory.
    ///
    /// The directory is new and empty, and is in the system's directory for
    /// temporary files. Its name begins with `namePrefix`, or on Windows
    /// with the first three characters of `namePrefix`.
    ///
    /// Aborts the current test when the directory cannot be created.
    ///
    explicit TemporaryDirectory(const char* namePrefix)
    {
        using namespace Slang;

        // `File::generateTemporary()` creates a file with a name that was
        // not in use, and has no counterpart that creates a directory. We
        // delete the file, and give its name to the directory.
        // `Path::createDirectory()` fails when something already exists
        // under that name, so a directory that exists after that call is
        // one that we created, and it is empty.
        //
        SLANG_CHECK_ABORT(
            SLANG_SUCCEEDED(File::generateTemporary(UnownedStringSlice(namePrefix), m_path)));
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(File::remove(m_path)));
        SLANG_CHECK_ABORT(Path::createDirectory(m_path));
    }

    //
    // A copy of this object would delete the same directory a second time,
    // so the type cannot be copied.
    //

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    /// Delete the temporary directory, along with everything in it.
    ///
    ~TemporaryDirectory()
    {
        // We do not check that the deletion succeeded, because a directory
        // that stays behind does no harm to the test that used it.
        //
        Slang::Path::removeNonEmpty(m_path);
    }

    /// Get the path of the temporary directory.
    ///
    const Slang::String& getPath() const { return m_path; }

private:
    //
    // The destructor deletes the directory that `m_path` names, along with
    // everything in it, so nothing but the constructor may set the path.
    //

    Slang::String m_path;
};

} // namespace SlangUnitTest
