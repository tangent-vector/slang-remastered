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
-- terms that this module shares with it: *location*, *interpolation*,
-- *parameter*, *range field*, *text field*, *nested struct*, and *reading
-- order*. An interpolation names a parameter or a location, and it can name
-- a member of that parameter or location as well, as `~expr.type` does.
--
-- This module adds one term: a *message* is the message of a diagnostic, of
-- one of its spans, or of one of its notes.
--
-- # Approach
--
-- The processed form has already divided the parameters and the locations
-- of a definition among the structs of its diagnostic: it lists those of the
-- struct of the diagnostic, and those of each nested struct. The module
-- keeps that division. It gives a struct one range field for each of its
-- locations, and the text field of each interpolation that names one of its
-- parameters or locations.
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
-- No comment of the helpers describes the processed form, so the following
-- list states what the module relies on:
--
-- - `params` and `locations` list the parameters and the locations of the
--   struct of the diagnostic, and the entry for each gives its `name`.
-- - `variadic_structs` has one entry for each nested struct, which the
--   helpers call a *variadic struct*. The entry gives the name of the nested
--   struct as `struct_name`, the name of its list as `list_name`, and its
--   own `params` and `locations`.
-- - Each parameter and each location of a definition is in one of those
--   lists, and in one only. A location is in a list of locations even when a
--   message interpolates it. The one exception is a parameter that the
--   definition interpolates only through its members, which is in no list.
-- - A variadic struct lists a parameter or a location when each use of it in
--   the definition is the `loc` of the variadic span or of the first span of
--   the variadic note, or an interpolation that names no member in the
--   message of the variadic span or in the variadic note's own message. The
--   helpers count the message of the first span of a variadic note, and the
--   further spans of the note, as uses outside the note.
-- - Each list is in the order in which the definition first gives its
--   entries, by the reading order: a location where a span first gives it,
--   and a parameter where a message first interpolates it without a member.
-- - `primary_span` is absent when the definition has no span.
--   `secondary_spans`, `notes`, and `variadic_structs` are never absent, and
--   each can be empty.
-- - A note has the parts of two messages: `message_parts` for its own
--   message, and `primary_span_message_parts` for the message of its first
--   span. Its `spans` holds its further spans, and is absent when the note
--   has none.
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
-- The entry for a message gives the parts of the processed message as
-- `parts`. For a message of a variadic span or note, the entry also gives
-- the name of the nested struct of that span or note as `nested_struct_name`.
-- A variadic note has two messages: its own, and the message of its first
-- span, which each of the notes that it stands for has as well.
--
local function getMessages(diagnostic)
	local messages = {}
	local function addMessage(message_parts, nested_struct_name)
		table.insert(messages, { parts = message_parts, nested_struct_name = nested_struct_name })
	end

	-- The reading order begins with the message of the diagnostic and the
	-- message of its first span. A definition without a span has no
	-- `primary_span`.
	addMessage(diagnostic.message_parts)
	if diagnostic.primary_span then
		addMessage(diagnostic.primary_span.message_parts)
	end

	-- The further spans come before the notes, whatever order the definition
	-- writes them in, because the helpers keep them in two lists. A span or
	-- a note has a `struct_name` only when it is variadic.
	for _, span in ipairs(diagnostic.secondary_spans) do
		addMessage(span.message_parts, span.struct_name)
	end

	-- Each note is followed by its spans: the message of its first span is
	-- `primary_span_message_parts`, and `spans` is absent for a note that
	-- has no further span. The helpers treat a further span of a variadic
	-- note as a span outside the note, so its message is a message of no
	-- nested struct.
	for _, note in ipairs(diagnostic.notes) do
		addMessage(note.message_parts, note.struct_name)
		addMessage(note.primary_span_message_parts, note.struct_name)
		for _, span in ipairs(note.spans or {}) do
			addMessage(span.message_parts)
		end
	end
	return messages
end

-- Get the interpolations of a list of messages, in the order of the list.
--
-- `messages` holds entries of the list that `getMessages` returns.
--
local function getInterpolationsOf(messages)
	local interpolations = {}
	for _, message in ipairs(messages) do
		for _, part in ipairs(message.parts) do
			if part.type == "interpolation" then
				table.insert(interpolations, part)
			end
		end
	end
	return interpolations
end

-- Can a message show the text fields of a struct?
--
-- `message` is an entry of the list that `getMessages` returns. `struct` is
-- the table that lists the parameters and the locations of the struct:
-- `diagnostic` itself, for the struct of the diagnostic, or an entry of
-- `diagnostic.variadic_structs`, for a nested struct.
--
local function canMessageShowTextFieldsOf(message, struct, diagnostic)
	-- Every message can show the text fields of the struct of the
	-- diagnostic.
	if struct == diagnostic then
		return true
	end

	-- A nested struct holds the fields of one of the spans or notes that a
	-- variadic span or note stands for, so only a message of that variadic
	-- span or note can show its text fields.
	return message.nested_struct_name == struct.struct_name
end

-- Raise an error unless each interpolation of a diagnostic definition has
-- its text field in a struct whose text fields its message can show.
--
-- `messages` holds the messages of the definition, as `getMessages` returns
-- them.
--
-- `describeFields` adds the text field of an interpolation to the struct
-- that lists the parameter or the location that the interpolation names.
-- The helpers add a location to the list of a struct when a span gives it,
-- and a parameter when an interpolation names it without a member. They
-- record nothing for an interpolation that names a member, so a definition
-- can have an interpolation of either of the following kinds, and this
-- function rejects both:
--
-- - No struct lists what the interpolation names, so no struct would have
--   its text field. A definition with the message
--   `"'~decl:Decl.name' is not valid"` and `span { loc = "location" }` is an
--   example: no struct lists `decl`.
-- - Only a nested struct lists what the interpolation names, and the message
--   of the interpolation cannot show the text fields of that struct. A
--   definition with the message `"ambiguous call to '~callee.name'"` is an
--   example when it otherwise uses `callee` only in
--   `variadic_note { cpp_name = "Candidate", span { loc = "callee:Decl" } }`:
--   only the nested struct `Candidate` lists `callee`, so `calleeName` would
--   be a field of `Candidate`, and the message of the diagnostic interpolates
--   it.
--
local function requireTextFieldInReachOfEachInterpolation(diagnostic, messages)
	-- We record which struct lists each parameter and each location.
	local struct_that_lists = {}
	local function recordEntriesOf(entries, struct)
		for _, entry in ipairs(entries) do
			struct_that_lists[entry.name] = struct
		end
	end
	recordEntriesOf(diagnostic.params, diagnostic)
	recordEntriesOf(diagnostic.locations, diagnostic)
	for _, variadic_struct in ipairs(diagnostic.variadic_structs) do
		recordEntriesOf(variadic_struct.params, variadic_struct)
		recordEntriesOf(variadic_struct.locations, variadic_struct)
	end

	for _, message in ipairs(messages) do
		for _, interpolation in ipairs(getInterpolationsOf({ message })) do
			local name = interpolation.param_name
			local struct = struct_that_lists[name]
			local error_start = "diagnostic '" .. diagnostic.name .. "' interpolates '~"
				.. getInterpolationKey(interpolation) .. "'"
			if not struct then
				error(error_start .. ", and it neither interpolates '~" .. name
					.. "' itself nor gives '" .. name .. "' as the location of a span")
			end
			if not canMessageShowTextFieldsOf(message, struct, diagnostic) then
				error(error_start .. " outside the variadic span or note '" .. struct.struct_name
					.. "', and it uses '" .. name .. "' itself only in that span or note")
			end
		end
	end
end

-- Get the name of the text field of an interpolation.
--
-- `name_is_location` says whether the interpolation names a location, and
-- not a parameter.
--
-- The text field of `~name` has the name of the parameter. A location
-- already has a range field of its name, so the text field of an
-- interpolation that names a location takes the suffix `Text`. The text
-- field of `~name.member` has the name of the parameter or location,
-- followed by the name of the member with its first letter in upper case.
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
-- `diagnostic` is a processed diagnostic definition. `struct` is the table
-- that lists the parameters and the locations of one of its structs:
-- `diagnostic` itself, for the struct of the diagnostic, or an entry of
-- `diagnostic.variadic_structs`, for a nested struct. `interpolations` holds
-- the interpolations of every message of the definition, by the reading
-- order.
--
-- Returns the fields in the order in which the struct declares them, which
-- the comment at the top of `slang-remastered-diagnostics.h` documents. The
-- entry for a field gives its C++ type as `cpp_type` and its name as `name`.
--
-- Raises an error when two fields would have the same name. The name of a
-- text field can equal the name of another field: for example, a location
-- `function` that a message interpolates has the text field `functionText`,
-- and so has a parameter `functionText`.
--
local function describeFields(diagnostic, struct, interpolations)
	local fields = {}
	local has_field_named = {}
	local function addField(cpp_type, name)
		if has_field_named[name] then
			error("diagnostic '" .. diagnostic.name .. "' gives two fields of one struct of the"
				.. " remastered front end the name '" .. name .. "'")
		end
		has_field_named[name] = true
		table.insert(fields, { cpp_type = cpp_type, name = name })
	end

	-- We add the text field of each interpolation that names the parameter
	-- or the location `name`, in the order of the interpolations. Several
	-- interpolations can share one text field, so we add a field only for
	-- the first interpolation that has its key.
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
	-- diagnostic. That family declares the locations first in a nested
	-- struct, and we do not follow it there, so that one order holds for
	-- every struct of the front end.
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
-- Raises an error for a definition that
-- `requireTextFieldInReachOfEachInterpolation` or `describeFields` rejects.
--
function M.describeStruct(diagnostic)
	local description = {
		diagnostic = diagnostic,
		struct_name = rich_diagnostics.toPascalCase(diagnostic.name),
		nested_structs = {},
	}

	-- `describeFields` finds the text fields of a struct among the
	-- interpolations of the whole definition: they are the text fields of
	-- the interpolations that name a parameter or a location that the
	-- struct lists. We first make sure that this rule gives each
	-- interpolation a text field that its message can show.
	local messages = getMessages(diagnostic)
	requireTextFieldInReachOfEachInterpolation(diagnostic, messages)
	local interpolations = getInterpolationsOf(messages)

	-- A processed definition lists the parameters and the locations of the
	-- struct of the diagnostic itself, as a variadic struct lists those of
	-- a nested struct, so `describeFields` takes either.
	description.fields = describeFields(diagnostic, diagnostic, interpolations)
	for _, variadic_struct in ipairs(diagnostic.variadic_structs) do
		table.insert(description.nested_structs, {
			struct_name = variadic_struct.struct_name,
			list_name = variadic_struct.list_name,
			fields = describeFields(diagnostic, variadic_struct, interpolations),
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
		table.insert(descriptions, M.describeStruct(diagnostic))
	end
	return descriptions
end

return M
