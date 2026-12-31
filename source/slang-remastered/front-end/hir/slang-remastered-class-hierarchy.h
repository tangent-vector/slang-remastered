// slang-remastered-class-hierarchy.h
#pragma once

///
/// This file declares the test of whether one class of a schema of the HIR contains
/// another.
///
/// Each schema of the HIR defines a hierarchy of classes, and the build generates an
/// enumeration from it whose enumerators have the order of the list that
/// `slang-remastered-class-hierarchy.lua` computes: a class is directly followed by the
/// classes that it contains, at any depth.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"

namespace SlangRemastered
{

/// Is the class at the position `classIndex` of the list of its schema the class at
/// the position `outerClassIndex`, or a class that it contains?
///
/// `containedClassCountOfOuterClass` is the number of the classes that the class at
/// `outerClassIndex` contains.
///
inline bool isIndexOfSameOrContainedClass(
    Index classIndex,
    Index outerClassIndex,
    Index containedClassCountOfOuterClass)
{
    // A class and the classes that it contains have consecutive positions, which begin
    // with the position of the class.
    //
    const Index lastClassIndex = outerClassIndex + containedClassCountOfOuterClass;
    return classIndex >= outerClassIndex && classIndex <= lastClassIndex;
}

} // namespace SlangRemastered
