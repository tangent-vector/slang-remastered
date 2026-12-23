-- slang-remastered-diagnostics.lua
--
-- This module describes the diagnostic structs of the remastered front end:
-- the C++ structs that `slang-remastered-diagnostics.h` declares. The
-- template in that header generates the structs from the descriptions, and
-- the comment at the top of the header says what the structs are for.
--
-- The module describes one struct for each diagnostic definition of
-- `source/slang/slang-diagnostics.lua`. It reads the definitions in the
-- processed form that `source/slang/slang-rich-diagnostics.h.lua` returns,
-- which is the form from which the build generates the structs of
-- `Slang::Diagnostics`, in `source/slang/slang-rich-diagnostics.h`.
--
-- A struct of `Slang::Diagnostics` holds a pointer to an AST node or to an IR
-- instruction, and the code that the build generates for the struct reads the
-- location and the text of a message out of that node or instruction. The
-- remastered front end has no types of its own yet for the things that a
-- diagnostic is about, so a struct that this module describes holds the same
-- information in two kinds of field, which the code that reports a diagnostic
-- fills in:
--
-- - A *range field* is a `SourceRange`, and holds a location of the
--   diagnostic.
-- - A *text field* is a `String`, and holds the text that a message of the
--   diagnostic shows in place of an interpolation.
--
-- The following terms are those of the diagnostic definitions:
--
-- - A *message* is the message of a diagnostic, of one of its spans, or of
--   one of its notes.
-- - An *interpolation* is a part of a message that names a parameter, as
--   `~name` does, or a member of a parameter, as `~expr.type` does.
-- - A *location* is what the `loc` of a span names. A definition may use the
--   name of a location in an interpolation as well, as the definition of
--   `function-redefinition` does with `function`.
-- - A *variadic* span or note stands for any number of spans or notes. The
--   locations and the parameters that only the variadic span or note uses are
--   fields of a *nested struct*, and the struct of the diagnostic holds a
--   list of those nested structs.
--

local registry = require("source/slang/slang-rich-diagnostics.h.lua")

local M = {}

-- Get the key that identifies the text field of an interpolation.
--
-- `part` is a part of a processed message that is an interpolation. Two
-- interpolations with the same key share one text field.
--
local function getInterpolationKey(part)
	if part.member_name then
		return part.param_name .. "." .. part.member_name
	end
	return part.param_name
end

-- Get the parts of every message of a diagnostic definition that are
-- interpolations, in the order in which the definition writes them.
--
local function getInterpolations(diagnostic)
	local interpolations = {}
	local function addInterpolationsOf(message_parts)
		for _, part in ipairs(message_parts) do
			if part.type == "interpolation" then
				table.insert(interpolations, part)
			end
		end
	end

	addInterpolationsOf(diagnostic.message_parts)
	if diagnostic.primary_span then
		addInterpolationsOf(diagnostic.primary_span.message_parts)
	end
	for _, span in ipairs(diagnostic.secondary_spans) do
		addInterpolationsOf(span.message_parts)
	end
	for _, note in ipairs(diagnostic.notes) do
		addInterpolationsOf(note.message_parts)
		addInterpolationsOf(note.primary_span_message_parts)
		for _, span in ipairs(note.spans or {}) do
			addInterpolationsOf(span.message_parts)
		end
	end
	return interpolations
end

-- Get the name of the text field of an interpolation.
--
-- `part` is the interpolation, and `is_location` says whether the parameter
-- that it names is a location of the diagnostic.
--
-- The text field of `~name` has the name of the parameter. A location already
-- has a range field of that name, so the text field of an interpolation that
-- names a location takes the suffix `Text`. The text field of `~name.member`
-- has the name of the parameter followed by the name of the member, with the
-- first letter of the member in upper case.
--
local function getTextFieldName(part, is_location)
	local member_name = part.member_name
	if member_name then
		return part.param_name .. member_name:sub(1, 1):upper() .. member_name:sub(2)
	end
	if is_location then
		return part.param_name .. "Text"
	end
	return part.param_name
end

-- Describe the fields of one struct.
--
-- `params` and `locations` are the parameters and the locations of a
-- processed diagnostic definition, or of one of its variadic structs.
-- `interpolations` holds the interpolations of the whole definition.
--
-- Returns the fields in the order in which the struct declares them: the
-- fields for the parameters come first, and the fields for the locations
-- follow. The text fields that belong to a location come directly after its
-- range field. The entry for a field gives its C++ type as `cpp_type` and its
-- name as `name`.
--
local function describeFields(params, locations, interpolations)
	local fields = {}

	-- We add the text field of each interpolation that names
	-- `param_name`. Several interpolations can share one text field, so we
	-- add a field only for the first interpolation that has its key.
	local function addTextFieldsOf(param_name, is_location)
		local has_text_field = {}
		for _, part in ipairs(interpolations) do
			local key = getInterpolationKey(part)
			if part.param_name == param_name and not has_text_field[key] then
				local field_name = getTextFieldName(part, is_location)
				table.insert(fields, { cpp_type = "String", name = field_name })
				has_text_field[key] = true
			end
		end
	end

	for _, param in ipairs(params) do
		addTextFieldsOf(param.name, false)
	end
	for _, location in ipairs(locations) do
		table.insert(fields, { cpp_type = "SourceRange", name = location.name })
		addTextFieldsOf(location.name, true)
	end
	return fields
end

-- Describe the struct of one processed diagnostic definition.
--
-- The result is a *struct description*, which has the following fields:
--
-- - `diagnostic` is the processed diagnostic definition.
-- - `class_name` is the name of the struct, which is the name of the struct
--   of `Slang::Diagnostics` for the same diagnostic.
-- - `fields` lists the fields of the struct, apart from its lists of nested
--   structs, as `describeFields` returns them.
-- - `nested_structs` lists the nested structs of the variadic spans and notes
--   of the diagnostic. The entry for a nested struct gives its name as
--   `struct_name`, the name of the list of those structs as `list_name`, and
--   its fields as `fields`.
--
-- Two names of one struct can be equal: for example, the text field of a
-- location named `function` and the text field of a parameter named
-- `functionText`. The module does not look for such a pair, and the C++
-- compiler rejects the struct that has one.
--
local function describeStruct(diagnostic)
	local description = {
		diagnostic = diagnostic,
		class_name = registry.toPascalCase(diagnostic.name),
		nested_structs = {},
	}
	local interpolations = getInterpolations(diagnostic)

	description.fields = describeFields(diagnostic.params, diagnostic.locations, interpolations)
	for _, variadic_struct in ipairs(diagnostic.variadic_structs) do
		table.insert(description.nested_structs, {
			struct_name = variadic_struct.struct_name,
			list_name = variadic_struct.list_name,
			fields = describeFields(variadic_struct.params, variadic_struct.locations, interpolations),
		})
	end
	return description
end

-- Get the struct description of each diagnostic definition, in the order of
-- the definitions.
--
function M.getStructDescriptions()
	local descriptions = {}
	for _, diagnostic in ipairs(registry.getDiagnostics()) do
		table.insert(descriptions, describeStruct(diagnostic))
	end
	return descriptions
end

return M
