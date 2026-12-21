-- Lua helper functions for rich diagnostic data processing
-- This file provides helper functions for FIDDLE templates that generate C++ code
-- from the diagnostic definitions in `slang-diagnostics.lua`.

-- Load shared helpers for edit distance functions
local helpers = dofile("source/slang/slang-diagnostics-helpers.lua")
local edit_distance = helpers.edit_distance
local find_similar = helpers.find_similar

-- Load the diagnostic definitions (this processes using helpers internally)
local diagnostics_module = dofile("source/slang/slang-diagnostics.lua")

local M = {}

-- Helper function to convert kebab-case name to PascalCase
function M.toPascalCase(name)
	local result = ""
	for word in name:gmatch("[^-]+") do
		result = result .. word:sub(1, 1):upper() .. word:sub(2):lower()
	end
	return result
end

-- Helper function to convert kebab-case name to lowerCamelCase
-- This matches the naming convention used by DiagnosticInfo::name in C++
-- which is what the -Wno-xxx flag lookup converts from kebab-case to
function M.toLowerCamelCase(name)
	local result = ""
	local first = true
	for word in name:gmatch("[^-]+") do
		if first then
			result = result .. word:lower()
			first = false
		else
			result = result .. word:sub(1, 1):upper() .. word:sub(2):lower()
		end
	end
	return result
end

-- Helper function to convert kebab-case name to snake_case
function M.toSnakeCase(name)
	return name:gsub("-", "_"):lower()
end

-- Get the name of the C++ `DiagnosticInfo` object for the diagnostic with the
-- given kebab-case name.
--
function M.getInfoObjectName(name)
	return M.toLowerCamelCase(name) .. "Info"
end

-- Does the message of a diagnostic have interpolations?
--
-- `diagnostic` is a processed diagnostic definition. The message is the
-- message of the diagnostic itself, and not the message of one of its spans
-- or of one of its notes.
--
function M.doesMessageHaveInterpolations(diagnostic)
	for _, part in ipairs(diagnostic.message_parts) do
		if part.type == "interpolation" then
			return true
		end
	end
	return false
end

--
-- A diagnostic definition may give a type to a parameter or to a location.
-- The type follows a `:`, as in `~returnType:Type` or `loc = "function:Decl"`,
-- and `slang-diagnostics-helpers.lua` converts it to lower case. We call the
-- lower-case form a *parameter type*; `type` and `decl` are the parameter
-- types of those two examples. A parameter has the parameter type `string`
-- when no use of the parameter in the definition gives it a type. Where the
-- code below says "location type", it means the parameter type of a location.
--
-- A *value representation* is a table that gives, for a parameter type, the
-- C++ type of its values, and the C++ expressions that read a location or a
-- member from one of those values. A value representation has the following
-- fields:
--
-- - `cpp_type_map` maps a parameter type to the C++ type of its values. Its
--   keys are the parameter types that a diagnostic definition can use with
--   the value representation: `getCppType` raises an error for any other
--   parameter type.
--
-- - `location_extractors` maps a parameter type to a Lua function. The
--   function takes a C++ expression for a value of the parameter type, and
--   returns a C++ expression for the `SourceLoc` of that value. The type of a
--   location must be a parameter type that has an entry in
--   `location_extractors`.
--
-- - `member_access_map` maps a parameter type to a table of the members that
--   a message can access on a value of the parameter type. The entry for a
--   member has two fields. `expr` is a Lua function that takes a C++
--   expression for the value and returns a C++ expression for the member.
--   `type` is the type of the member: either a parameter type, or `sourceloc`
--   for a member that is a `SourceLoc`.
--
-- The functions `getCppType`, `getLocationExpr`, and `resolveMemberAccess`
-- each have a value representation as their first parameter, and they read
-- no other mapping from parameter types. The template that calls them
-- therefore chooses the C++ types of the code that it generates, and this
-- module does not. A template whose generated code must not include the C++
-- headers of the AST, which are the headers in `source/slang/ast`, can pass a
-- value representation of its own in place of `pointer_value_representation`,
-- which is the only value representation that this module defines.
--
-- A value representation holds only what these three functions need. Two
-- kinds of choice that depend on the C++ type of a value lie outside it:
--
-- - A template that passes a value representation makes every choice of its
--   own that depends on the C++ type of a value, such as the choice of the
--   initializer of a field.
--
-- - `slang-diagnostics-helpers.lua` selects the values that the generated
--   code tests for null, and it does not consult a value representation. It
--   selects among the locations that have a type, and among the values of the
--   parameter types `decl`, `expr`, `stmt`, and `val`. A value representation
--   therefore has to give those four parameter types, and every parameter
--   type that has an entry in its `location_extractors`, a C++ type that
--   converts to `bool`.
--

-- `pointer_value_representation` is the value representation in which a
-- value that denotes an AST node or an IR instruction is a pointer to that
-- node or instruction. For example, a value of the parameter type `decl` is a
-- `Decl*`.
--
-- The location extractors and the member accessors of this value
-- representation read members of those nodes and instructions, and some of
-- its C++ types, such as `QualType`, are types that the headers of the AST
-- define. C++ code that is generated with this value representation
-- therefore needs the C++ headers of the AST and of the IR.
--
M.pointer_value_representation = {}

M.pointer_value_representation.cpp_type_map = {
	string = "String",
	type = "Type*",
	qualtype = "QualType",
	int = "int64_t",
	name = "Name*",
	decl = "Decl*",
	expr = "Expr*",
	stmt = "Stmt*",
	val = "Val*",
	modifier = "Modifier*",
	irinst = "IRInst*",
	parampassingmode = "ParamPassingMode",
	capabilityatomlist = "List<CapabilityAtom>",
	astnodetype = "ASTNodeType",
	codegentarget = "CodeGenTarget",
	declvisibility = "DeclVisibility",
}

-- Get the C++ expression for the `loc` field of the object that the C++
-- expression `pointer_expr` points to.
--
local function getLocFieldExpr(pointer_expr)
	return pointer_expr .. "->loc"
end

M.pointer_value_representation.location_extractors = {
	-- A diagnostic about a declaration points at the name of the declaration
	-- when that name has a valid location, and `getDiagnosticPos` implements
	-- that choice for a `Decl*`.
	decl = function(decl_expr) return "getDiagnosticPos(" .. decl_expr .. ")" end,
	expr = getLocFieldExpr,
	stmt = getLocFieldExpr,
	type = getLocFieldExpr,
	val = getLocFieldExpr,
	name = getLocFieldExpr,
	modifier = getLocFieldExpr,
	irinst = function(inst_expr) return inst_expr .. "->sourceLoc" end,
}

M.pointer_value_representation.member_access_map = {
	expr = {
		type = { expr = function(base) return base .. "->type" end, type = "type" },
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	decl = {
		name = { expr = function(base) return base .. "->getName()" end, type = "name" },
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	type = {
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	stmt = {
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	val = {
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	name = {
		text = { expr = function(base) return base .. "->text" end, type = "string" },
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	modifier = {
		loc = { expr = getLocFieldExpr, type = "sourceloc" },
	},
	irinst = {
		sourceLoc = { expr = function(base) return base .. "->sourceLoc" end, type = "sourceloc" },
	},
}

-- Get the C++ type that `value_representation` gives to the values of the
-- parameter type `param_type`.
--
-- Raises an error when `value_representation` has no C++ type for
-- `param_type`. The error lists the parameter types for which
-- `value_representation` has one.
--
function M.getCppType(value_representation, param_type)
	local mapped = value_representation.cpp_type_map[param_type]
	if not mapped then
		local supported = {}
		for key in pairs(value_representation.cpp_type_map) do
			supported[#supported + 1] = key
		end
		table.sort(supported)

		-- Find similar types using edit distance
		local similar = find_similar(param_type, supported, 3)

		local msg = "Unknown type '" .. param_type .. "' in diagnostic parameter."

		if #similar > 0 then
			msg = msg .. "\n  Did you mean: "
			local suggestions = {}
			for i, s in ipairs(similar) do
				if i <= 3 then  -- Limit to top 3 suggestions
					table.insert(suggestions, "'" .. s.name .. "'")
				end
			end
			msg = msg .. table.concat(suggestions, ", ") .. "?"
		end

		msg = msg .. "\n  Supported types: " .. table.concat(supported, ", ")

		error(msg)
	end
	return mapped
end

-- Get the C++ expression for the `SourceLoc` of a location.
--
-- The parameters after `value_representation` are as follows:
--
-- - `location_name` is the name that the diagnostic definition gives to the
--   location. The function uses it only to name the location in an error.
-- - `location_type` is the parameter type of the location, or nil for a
--   location that has no type.
-- - `location_value_expr` is a C++ expression for the value of the location.
--
-- The value of a location that has no type is a `SourceLoc` already, so the
-- result for such a location is `location_value_expr` itself.
--
-- Raises an error when `value_representation` has no location extractor for
-- `location_type`. The error names the location, and lists the parameter
-- types for which `value_representation` has a location extractor.
--
function M.getLocationExpr(value_representation, location_name, location_type, location_value_expr)
	if not location_type then
		-- Plain SourceLoc
		return location_value_expr
	end

	local extractor = value_representation.location_extractors[location_type]
	if not extractor then
		-- Build a list of valid types for suggestion
		local valid_types = {}
		for k in pairs(value_representation.location_extractors) do
			table.insert(valid_types, k)
		end

		-- Find similar types
		local similar = find_similar(location_type, valid_types, 3)

		-- Check if user might have meant SourceLoc
		local sourceloc_dist = edit_distance(location_type:lower(), "sourceloc")
		local might_mean_sourceloc = sourceloc_dist <= 3

		-- Build error message with suggestions
		local msg = "Unknown location type '" .. location_type .. "' for location '" .. location_name .. "'."

		if might_mean_sourceloc then
			msg = msg .. "\n  Hint: For a plain SourceLoc, omit the type annotation: use '" .. location_name .. "' instead of '" .. location_name .. ":" .. location_type .. "'."
		end

		if #similar > 0 then
			msg = msg .. "\n  Did you mean: "
			local suggestions = {}
			for i, s in ipairs(similar) do
				if i <= 3 then  -- Limit to top 3 suggestions
					table.insert(suggestions, "'" .. s.name .. "'")
				end
			end
			msg = msg .. table.concat(suggestions, ", ") .. "?"
		end

		table.sort(valid_types)
		msg = msg .. "\n  Valid location types: " .. table.concat(valid_types, ", ")

		error(msg)
	end

	return extractor(location_value_expr)
end

-- Resolve an access to a member of a value into the C++ expression for the
-- member and the type of the member.
--
-- The parameters after `value_representation` are as follows:
--
-- - `base_type` is the parameter type of the value.
-- - `member_name` is the name of the member. It names a member of the value
--   itself, and not a member of a member.
-- - `base_expr` is a C++ expression for the value.
--
-- Returns two values: the C++ expression for the member, and the type that
-- the `member_access_map` of `value_representation` gives for the member.
--
-- Raises an error when `value_representation` has no members for
-- `base_type`, or no member named `member_name` among them.
--
function M.resolveMemberAccess(value_representation, base_type, member_name, base_expr)
	local type_members = value_representation.member_access_map[base_type]
	if not type_members then
		error("Type '" .. base_type .. "' has no known members (accessing ." .. member_name .. ")")
	end

	local member_info = type_members[member_name]
	if not member_info then
		local available = {}
		for m in pairs(type_members) do
			table.insert(available, m)
		end
		table.sort(available)
		error("Type '" .. base_type .. "' has no member '" .. member_name .. "'. Available members: " ..
		      table.concat(available, ", "))
	end

	return member_info.expr(base_expr), member_info.type
end

-- Helper function to convert severity names to C++ Severity enum values
local severity_map = {
	["ignored"] = "Severity::Disable",
	["note"] = "Severity::Note",
	["warning"] = "Severity::Warning",
	["error"] = "Severity::Error",
	["fatal"] = "Severity::Fatal",
	["internal"] = "Severity::Internal",
}

function M.getSeverityEnum(severity_name)
	local mapped = severity_map[severity_name]
	if not mapped then
		local supported = {}
		for key in pairs(severity_map) do
			supported[#supported + 1] = key
		end
		table.sort(supported)
		error(
			"Unknown severity '"
				.. tostring(severity_name)
				.. "'. Supported severities: "
				.. table.concat(supported, ", ")
		)
	end
	return mapped
end

-- Helper function to convert warning-level (group) names to C++ WarningLevel enum values.
local warning_level_map = {
	["default"] = "WarningLevel::Default",
	["all"] = "WarningLevel::All",
	["extra"] = "WarningLevel::Extra",
	["pedantic"] = "WarningLevel::Pedantic",
}

function M.getWarningLevelEnum(level_name)
	-- Default to the always-on group when a diagnostic carries no explicit level.
	local mapped = warning_level_map[level_name or "default"]
	if not mapped then
		local supported = {}
		for key in pairs(warning_level_map) do
			supported[#supported + 1] = key
		end
		table.sort(supported)
		error(
			"Unknown warning level '"
				.. tostring(level_name)
				.. "'. Supported levels: "
				.. table.concat(supported, ", ")
		)
	end
	return mapped
end

-- Get all processed diagnostic definitions
function M.getDiagnostics()
	return diagnostics_module
end

return M
