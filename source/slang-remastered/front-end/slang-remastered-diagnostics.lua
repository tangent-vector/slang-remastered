-- slang-remastered-diagnostics.lua
--
-- This module describes the diagnostic structs of the remastered front end:
-- the C++ structs that `slang-remastered-diagnostics.h` declares. The
-- template in that header generates the structs from the descriptions, and
-- the comment at the top of the header says what the structs are for.
--
-- The module describes one struct for each diagnostic definition of
-- `source/slang/slang-diagnostics.lua`. It reads the definitions in their
-- *processed form*, which `process_diagnostics` in
-- `source/slang/slang-diagnostics-helpers.lua` builds, and which
-- `getDiagnostics` in `source/slang/slang-rich-diagnostics.h.lua` returns.
-- The build generates the structs of `Slang::Diagnostics`, in
-- `source/slang/slang-rich-diagnostics.h`, from the same form.
--
-- # Terms
--
-- The comment at the top of `slang-remastered-diagnostics.h` defines the
-- terms that this module shares with it: *primary span*, *secondary span*,
-- *interpolation*, *location*, *parameter*, *range field*, *text field*,
-- *variadic*, *nested struct*, *belongs to*, and *reading order*. An
-- interpolation names a parameter or a location, and it can name a member of
-- that parameter or location as well, as `~expr.type` does.
--
-- A *message*, in this module, is the message of a diagnostic, of one of its
-- spans, or of one of its notes.
--
-- # Approach
--
-- `process_diagnostics` has already decided to which struct each parameter
-- and each location of a definition belongs: the processed form lists those
-- of the struct of the diagnostic, and those of each nested struct. The
-- module keeps that division. It gives a struct one range field for each
-- location that belongs to it, and the text field of each interpolation that
-- names a parameter or a location that belongs to it.
--
-- `source/slang/slang-rich-diagnostics.h.lua` also defines *value
-- representations*, by which a template chooses the C++ type that holds the
-- value of a parameter or of a location, and reads a member such as
-- `~expr.type` out of that value. This module uses none. The remastered
-- front end has no types of its own yet for the things that a diagnostic is
-- about, so a struct holds the text of each interpolation, and text has no
-- member to read: `~expr` and `~expr.type` need a text field each.
--
-- # What the Module Relies on in the Processed Form
--
-- No comment of `source/slang/slang-diagnostics-helpers.lua`, which this
-- file calls the helpers, describes the processed form, so the following
-- list states what the module and the template that uses it rely on:
--
-- - A definition gives its `name`, its `severity`, and its `code`, and the
--   parts of its message as `message_parts`. A span gives the parts of its
--   message as `message_parts` as well.
-- - `params` and `locations` list the parameters and the locations that
--   belong to the struct of the diagnostic, and the entry for each gives its
--   `name`.
-- - `variadic_structs` has one entry for each nested struct, which the
--   helpers call a *variadic struct*. The entry gives the name of the nested
--   struct as `struct_name`, the name of its list as `list_name`, and its
--   own `params` and `locations`. The entries are in the reading order of
--   their variadic spans and notes.
-- - Each parameter and each location of a definition is in one of those
--   lists, and in one only. A location is in a list of locations even when a
--   message interpolates it. The one exception is a parameter that the
--   definition interpolates only through its members, which is in no list.
-- - The helpers record a use of a parameter or of a location for the `loc`
--   of a span, and for an interpolation that names no member. They record no
--   use for an interpolation that names a member.
-- - A variadic struct lists a parameter or a location when each recorded use
--   of it is the `loc` of the variadic span or of the primary span of the
--   variadic note, or an interpolation in the message of the variadic span or
--   in the variadic note's own message. The helpers count the message of the
--   primary span of a variadic note, and the secondary spans of the note, as
--   uses outside the note.
-- - Each list is in the order in which the definition first gives its
--   entries, by the reading order: a location where a span first marks it,
--   and a parameter where a message first interpolates it without a member.
-- - `primary_span` is the primary span of a definition, and is absent when
--   the definition has no span. `secondary_spans` holds its secondary spans.
--   That list, `notes`, and `variadic_structs` are never absent, and each
--   can be empty.
-- - A note has the parts of two messages: `message_parts` for its own
--   message, and `primary_span_message_parts` for the message of its primary
--   span, which is an empty list when that span has no message. Its `spans`
--   holds its secondary spans, and is absent when the note has none.
--
-- # What the Module Requires of a Definition
--
-- The module requires three conditions of a definition, and it checks none
-- of them. The following list gives each condition, with what happens today
-- to a definition that breaks it:
--
-- - For each parameter, some interpolation names it without a member. A
--   definition breaks this condition when `~decl:Decl.name` is its only use
--   of `decl`: the processed form then has `decl` in no list, so the module
--   describes no text field for the interpolation. The template that generates
--   `toGenericDiagnostic()` in `source/slang/slang-rich-diagnostics.cpp`
--   raises the error `Type 'string' has no known members` for the definition.
-- - An interpolation that names what belongs to a nested struct is in a
--   message of the variadic span or note of that struct: the message of the
--   variadic span, or one of the two messages of the variadic note. Only an
--   interpolation that names a member can break this condition, as
--   `~callee.name` does in the message of a diagnostic that otherwise uses
--   `callee` only in `variadic_note { cpp_name = "Candidate", message =
--   "candidate", span { loc = "callee:Decl" } }`.
--   The module describes the text field `calleeName` in the nested struct
--   `Candidate`, and a diagnostic holds a list of those structs, so its
--   message has no one `calleeName` to show. The same template raises the
--   same error for the definition.
-- - No two fields of one struct have the same name. One definition that
--   breaks this condition interpolates its location `function`, whose text
--   field is `functionText`, and has a parameter `functionText` as well. The
--   templates of `source/slang/slang-rich-diagnostics.h` and of
--   `source/slang/slang-rich-diagnostics.cpp` accept the definition, and
--   the module describes both fields. The Microsoft C++ compiler rejects a
--   source file that includes `slang-remastered-diagnostics.h`: it reports
--   error C2086, a redefinition, at the second declaration of `functionText`
--   in the file that the build generates from that header.
--

local rich_diagnostics = require("source/slang/slang-rich-diagnostics.h.lua")

local M = {}

-- Get the key that identifies the text field of an interpolation.
--
-- `interpolation` is a part of a processed message whose `type` is
-- `"interpolation"`. It gives the name of its parameter or location as
-- `param_name`, and the name of its member, when it names one, as
-- `member_name`.
--
-- Two interpolations with the same key share one text field.
--
local function getInterpolationKey(interpolation)
	if interpolation.member_name then
		return interpolation.param_name .. "." .. interpolation.member_name
	end
	return interpolation.param_name
end

-- Get the messages of a diagnostic definition, by the reading order of the
-- definition.
--
-- The entry for a message is the list of the parts of the processed message.
--
local function getMessages(diagnostic)
	local messages = {}

	-- The reading order begins with the message of the diagnostic and the
	-- message of its primary span. A definition without a span has no
	-- `primary_span`.
	table.insert(messages, diagnostic.message_parts)
	if diagnostic.primary_span then
		table.insert(messages, diagnostic.primary_span.message_parts)
	end

	-- The secondary spans come before the notes, whatever order the definition
	-- writes them in, because the helpers keep them in two lists.
	for _, span in ipairs(diagnostic.secondary_spans) do
		table.insert(messages, span.message_parts)
	end

	-- Each note is followed by its spans: the message of its primary span is
	-- `primary_span_message_parts`, and `spans` is absent for a note that
	-- has no secondary span.
	for _, note in ipairs(diagnostic.notes) do
		table.insert(messages, note.message_parts)
		table.insert(messages, note.primary_span_message_parts)
		for _, span in ipairs(note.spans or {}) do
			table.insert(messages, span.message_parts)
		end
	end
	return messages
end

-- Get the interpolations of a list of messages, in the order of the list.
--
-- `messages` is a list of messages, as `getMessages` returns one.
--
local function getInterpolationsOf(messages)
	local interpolations = {}
	for _, message_parts in ipairs(messages) do
		for _, part in ipairs(message_parts) do
			if part.type == "interpolation" then
				table.insert(interpolations, part)
			end
		end
	end
	return interpolations
end

-- Get the name of the text field of an interpolation.
--
-- `name_is_location` says whether the interpolation names a location, and
-- not a parameter.
--
-- The text field of `~name` has the name `name` for a parameter. A
-- location already has a range field of its name, so the text field of
-- `~name` takes the suffix `Text` for a location. The text field of
-- `~name.member` has the name of the parameter or location, followed by
-- the name of the member with its first letter in upper case.
--
local function getTextFieldName(interpolation, name_is_location)
	local member_name = interpolation.member_name
	if member_name then
		return interpolation.param_name .. member_name:sub(1, 1):upper() .. member_name:sub(2)
	end
	if name_is_location then
		return interpolation.param_name .. "Text"
	end
	return interpolation.param_name
end

-- Describe the text fields and the range fields of one struct.
--
-- `struct` is the table that lists the parameters and the locations of one
-- of the structs of a processed diagnostic definition: the definition
-- itself, for the struct of the diagnostic, or an entry of its
-- `variadic_structs`, for a nested struct. `interpolations` holds the
-- interpolations of every message of the definition, by the reading order.
--
-- Returns the fields in the order in which the struct declares them, which
-- the comment at the top of `slang-remastered-diagnostics.h` documents. The
-- entry for a field gives its C++ type as `cpp_type` and its name as `name`.
--
local function describeFields(struct, interpolations)
	local fields = {}
	local function addField(cpp_type, name)
		table.insert(fields, { cpp_type = cpp_type, name = name })
	end

	-- We add the text field of each interpolation that names the parameter
	-- or the location `name`, in the order of the interpolations. Several
	-- interpolations can share one text field, so we add a field only for
	-- the first interpolation that has its key. A call reads only the
	-- interpolations that name `name`, so its table of keys lasts for one call.
	local function addTextFieldsOf(name, name_is_location)
		local has_text_field_for = {}
		for _, interpolation in ipairs(interpolations) do
			local key = getInterpolationKey(interpolation)
			if interpolation.param_name == name and not has_text_field_for[key] then
				addField("String", getTextFieldName(interpolation, name_is_location))
				has_text_field_for[key] = true
			end
		end
	end

	-- The fields of the parameters come before the fields of the locations,
	-- as they do in the struct of `Slang::Diagnostics` for the same
	-- diagnostic. The structs of `Slang::Diagnostics` declare the locations
	-- first in a nested struct, and we do not follow them there, so that one
	-- order holds for every struct of the front end.
	for _, param in ipairs(struct.params) do
		addTextFieldsOf(param.name, false)
	end

	-- The text fields of a location come directly after its range field, so
	-- that the fields of one location stand together.
	for _, location in ipairs(struct.locations) do
		addField("SourceRange", location.name)
		addTextFieldsOf(location.name, true)
	end
	return fields
end

-- Describe the struct of one processed diagnostic definition.
--
-- The result is a *struct description*, which has the following fields:
--
-- - `diagnostic` is the processed diagnostic definition.
-- - `struct_name` is the name of the struct.
-- - `fields` lists the text fields and the range fields of the struct, as
--   `describeFields` returns them.
-- - `nested_structs` lists the nested structs of the diagnostic, in the
--   order in which the struct declares them. The entry for a nested struct
--   gives its name as `struct_name`, the name of the list of those structs
--   as `list_name`, and its fields as `fields`.
--
-- The names of the struct, of a nested struct, and of a list are those of
-- the struct of `Slang::Diagnostics` for the same diagnostic.
--
local function describeStruct(diagnostic)
	local description = {
		diagnostic = diagnostic,
		struct_name = rich_diagnostics.toPascalCase(diagnostic.name),
		nested_structs = {},
	}

	-- `describeFields` finds the text fields of a struct among the
	-- interpolations of the whole definition: they are the text fields of
	-- the interpolations that name a parameter or a location that belongs
	-- to the struct.
	local interpolations = getInterpolationsOf(getMessages(diagnostic))

	-- A processed definition lists the parameters and the locations of the
	-- struct of the diagnostic itself, as a variadic struct lists those of
	-- a nested struct, so `describeFields` takes either.
	description.fields = describeFields(diagnostic, interpolations)
	for _, variadic_struct in ipairs(diagnostic.variadic_structs) do
		table.insert(description.nested_structs, {
			struct_name = variadic_struct.struct_name,
			list_name = variadic_struct.list_name,
			fields = describeFields(variadic_struct, interpolations),
		})
	end
	return description
end

-- Get the struct description of each diagnostic definition, in the order of
-- the definitions.
--
function M.getStructDescriptions()
	local descriptions = {}
	for _, diagnostic in ipairs(rich_diagnostics.getDiagnostics()) do
		table.insert(descriptions, describeStruct(diagnostic))
	end
	return descriptions
end

return M
