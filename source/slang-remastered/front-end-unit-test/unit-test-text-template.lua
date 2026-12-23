-- unit-test-text-template.lua

--
-- This file holds the data from which the text template in
-- `unit-test-text-template.cpp` generates code. The template loads the file in the
-- same way that a text template of the front end loads a schema, which
-- `../front-end/front-end.md` describes.
--

return {
    -- The numbers whose sum the template computes. The unit test in
    -- `unit-test-text-template.cpp` repeats them in the value that it expects.
    terms = { 1, 2, 3, 4 },
}
