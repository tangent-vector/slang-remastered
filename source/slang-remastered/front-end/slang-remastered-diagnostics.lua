-- slang-remastered-diagnostics.lua
--
-- This module describes the diagnostic structs of the remastered front end:
-- the C++ structs that `slang-remastered-diagnostics.h` declares. The text
-- template in that header generates the structs from the descriptions. The
-- module also supplies the C++ expressions from which the text template in
-- `slang-remastered-diagnostics.cpp` generates the member functions of the
-- structs. The comment at the top of the header says what the structs are
-- for, and `front-end.md` says what a text template is.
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
-- # Expressions
--
-- `getRangeExpr` and `getMessageExpr` return C++ expressions, which a
-- template writes into a member function of the struct of a diagnostic. The
-- module chooses how an expression reads a field, and the template chooses
-- the statements around the expression:
--
-- - An expression reads a field of the struct of the diagnostic through
--   `this`, so that no local variable of the member function can hide the
--   field.
-- - An expression reads a field of a nested struct from a variable that
--   holds one element of the list of those structs. The module gives the
--   name of the variable as `nested_struct_variable_name`. The template
--   declares the variable, as the variable of a loop over the list, around
--   each expression for a variadic span or note.
-- - An expression for a message names `StringBuilder` without a qualifier.
--
-- # What the Module Relies on in the Processed Form
--
-- No comment of `source/slang/slang-diagnostics-helpers.lua`, which this
-- file calls the helpers, describes the processed form, so the following
-- list states what the module and the two templates that use it rely on:
--
-- - A definition gives its `name`, its `severity`, and its `code`, and the
--   parts of its message as `message_parts`. A span gives the parts of its
--   message as `message_parts` as well. A part whose `type` is `"text"`
--   gives its text as `content`, and every other part is an interpolation,
--   whose `type` is `"interpolation"`.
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
-- - A span or a note gives the name of its location as `location_name`,
--   which for a note is the location of its primary span. Its `variadic` is
--   true when it is variadic, and it then gives the name of its nested
--   struct as `struct_name`.
--
-- # What the Module Requires of a Definition
--
-- The module requires four conditions of a definition, and it checks none
-- of them. The following list gives each condition, with what happens today
-- to a definition that breaks it:
--
-- - For each parameter, some interpolation names it without a member. A
--   definition breaks this condition when `~decl:Decl.name` is its only use
--   of `decl`: the processed form then has `decl` in no list, so the module
--   describes no text field for the interpolation, and `getMessageExpr`
--   stops with Lua's error for the concatenation of a nil value. The template
--   that generates `toGenericDiagnostic()` in
--   `source/slang/slang-rich-diagnostics.cpp` raises the error
--   `Type 'string' has no known members` for the definition.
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
-- - The text of a message is the content of a C++ string literal, except
--   that a double quote stands in the text as itself, without a backslash.
--   The text is the string that Lua makes of what a definition writes, and
--   not the spelling in `source/slang/slang-diagnostics.lua`: a definition
--   there writes `\\n` for the C++ escape sequence `\n`, and `\"` for a
--   double quote. `getMessageExpr` puts a backslash before each double quote
--   of the text and writes the result between the double quotes of a string
--   literal, as the template that generates `toGenericDiagnostic()` in
--   `source/slang/slang-rich-diagnostics.cpp` does. Apart from that
--   backslash, the code that the build generates from this module and from
--   that template holds the text of a definition that breaks this condition
--   unchanged.
--

local rich_diagnostics = require("source/slang/slang-rich-diagnostics.h.lua")

local M = {}

-- The name of the C++ variable from which generated code reads the fields of
-- a nested struct.
--
-- The section `# Expressions` of the comment at the top of this file says
-- where a template declares a variable of this name.
--
M.nested_struct_variable_name = "item"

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
-- It also says what the field holds: the entry for a range field gives the
-- name of its location as `location_name`, and the entry for a text field
-- gives the key of its interpolations as `interpolation_key`.
--
local function describeFields(struct, interpolations)
	local fields = {}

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
				table.insert(fields, {
					cpp_type = "String",
					name = getTextFieldName(interpolation, name_is_location),
					interpolation_key = key,
				})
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
		table.insert(fields, {
			cpp_type = "SourceRange",
			name = location.name,
			location_name = location.name,
		})
		addTextFieldsOf(location.name, true)
	end
	return fields
end

-- Record the C++ expression that reads each field of one struct.
--
-- `fields` holds the fields of the struct, as `describeFields` returns them,
-- and `expr_prefix` is the C++ text that comes before the name of a field in
-- an expression that reads the field. The function records the expression
-- for a range field in `description.range_exprs`, under the name of its
-- location, and the expression for a text field in `description.text_exprs`,
-- under the key of its interpolations. The two tables exist before the
-- call. Range fields and text fields have a table each, because one text
-- can be both the name of a location and the key of an interpolation of
-- that location. An expression replaces one that an earlier call recorded
-- under the same name or key.
--
local function recordFieldExprs(description, fields, expr_prefix)
	for _, field in ipairs(fields) do
		local expr = expr_prefix .. field.name

		-- `describeFields` gives the entry of a range field a
		-- `location_name`, and the entry of a text field an
		-- `interpolation_key`.
		if field.location_name then
			description.range_exprs[field.location_name] = expr
		else
			description.text_exprs[field.interpolation_key] = expr
		end
	end
end

-- Describe the struct of one processed diagnostic definition.
--
-- The result is a *struct description*, which has the following fields:
--
-- - `diagnostic` is the processed diagnostic definition.
-- - `struct_name` is the name of the struct.
-- - `info_object_name` is the name of the `DiagnosticInfo` object of the
--   diagnostic, which `source/slang/slang-diagnostic-infos.h` declares in
--   `Slang::Diagnostics`.
-- - `severity_expr` is the C++ expression for the severity that the
--   definition gives the diagnostic, such as `Severity::Error`.
-- - `fields` lists the text fields and the range fields of the struct, as
--   `describeFields` returns them.
-- - `nested_structs` lists the nested structs of the diagnostic, in the
--   order in which the struct declares them. The entry for a nested struct
--   gives its name as `struct_name`, the name of the list of those structs
--   as `list_name`, and its fields as `fields`.
-- - `range_exprs` and `text_exprs` hold the C++ expressions that read the
--   fields, as `recordFieldExprs` records them. `getRangeExpr` and
--   `getMessageExpr` look an expression up there.
--
-- The names of the struct, of a nested struct, and of a list are those of
-- the struct of `Slang::Diagnostics` for the same diagnostic.
--
-- The description is right for a definition that meets the conditions that
-- the comment at the top of this file lists, and the function does not
-- check them.
--
local function describeStruct(diagnostic)
	local description = {
		diagnostic = diagnostic,
		struct_name = rich_diagnostics.toPascalCase(diagnostic.name),
		info_object_name = rich_diagnostics.getInfoObjectName(diagnostic.name),
		severity_expr = rich_diagnostics.getSeverityEnum(diagnostic.severity),
		nested_structs = {},
		range_exprs = {},
		text_exprs = {},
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

	-- An expression reads a field of the struct of the diagnostic through
	-- `this`, and a field of a nested struct from the variable that holds
	-- one element of the list, as the section `# Expressions` of the comment
	-- at the top of this file says. No parameter and no location belongs to
	-- two structs, so no two of the calls below record an expression under
	-- the same name or the same key.
	recordFieldExprs(description, description.fields, "this->")
	for _, nested_struct in ipairs(description.nested_structs) do
		recordFieldExprs(description, nested_struct.fields, M.nested_struct_variable_name .. ".")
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

-- Get the nested struct of a variadic span or note.
--
-- `span_or_note` is a span or a note of the processed diagnostic definition
-- of `description`. Returns the entry of `description.nested_structs` for
-- the span or note, or nil when the span or note is not variadic.
--
function M.getNestedStruct(description, span_or_note)
	if not span_or_note.variadic then
		return nil
	end
	for _, nested_struct in ipairs(description.nested_structs) do
		if nested_struct.struct_name == span_or_note.struct_name then
			return nested_struct
		end
	end

	-- `describeStruct` describes a nested struct for each entry of
	-- `variadic_structs`, and the helpers add such an entry for each variadic
	-- span or note, so the loop above always returns.
	error("diagnostic '" .. description.diagnostic.name .. "' has no nested struct '"
		.. span_or_note.struct_name .. "'")
end

-- Get the C++ expression for the `SourceRange` of the location of a span or
-- of a note.
--
-- `span_or_note` is a span or a note of the processed diagnostic definition
-- of `description`. The location of a note is the location of its primary
-- span. The section `# Expressions` of the comment at the top of this file
-- says where the expression is valid.
--
-- Every location of a definition has an expression, because the processed
-- form lists each location in one list of locations, and `describeFields`
-- describes a range field for each entry of such a list.
--
function M.getRangeExpr(description, span_or_note)
	return description.range_exprs[span_or_note.location_name]
end

-- Get the C++ expression for the text of a message, as a `String`.
--
-- `message_parts` is the processed form of a message of the diagnostic
-- definition of `description`.
--
-- The expression writes the parts of the message into a `StringBuilder`, in
-- order: the text of a part that is text, and the value of the text field of
-- a part that is an interpolation. It has that form for every message,
-- whatever the number of its parts. The section `# Expressions` of the
-- comment at the top of this file says where the expression is valid, and
-- the first, the second, and the fourth condition of that comment say what
-- the function requires of the definition.
--
function M.getMessageExpr(description, message_parts)
	local expr = "(StringBuilder{}"
	for _, part in ipairs(message_parts) do
		if part.type == "text" then
			-- The module requires the text to be the content of a C++
			-- string literal in which a double quote stands as itself, as
			-- the comment at the top of this file says, so we put a
			-- backslash before each double quote.
			expr = expr .. ' << "' .. part.content:gsub('"', '\\"') .. '"'
		else
			-- Every part that is not text is an interpolation. Its text
			-- field has an expression when the definition meets the first
			-- condition of the comment at the top of this file.
			expr = expr .. " << " .. description.text_exprs[getInterpolationKey(part)]
		end
	end
	return expr .. ").produceString()"
end

return M
