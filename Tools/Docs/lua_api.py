"""
Writes the Lua API reference as Markdown pages, read from the definition files of Resources/Engine/Lua.

The definition files are the source of truth: each documents a type with LuaLS annotations (---@class, ---@enum,
---@field, ---@param, ---@return, ---@overload) above its functions. This module reads them into types and writes
one page per definition file, in folders named as the definition files' folders, and an index page.

    python Tools/Docs/lua_api.py <output folder>

Only the Python standard library is used.
"""

import os
import re
import sys
from dataclasses import dataclass, field


REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEFINITIONS = os.path.join(REPO_ROOT, "Resources", "Engine", "Lua")
REPO_URL = "https://github.com/Lost-Things-Studio/Lost"
# Where the manual's pages are, seen from the folder the reference is written to
MANUAL = "../manual"
API_HEADER = os.path.join(REPO_ROOT, "Sources", "OvCore", "include", "OvCore", "Scripting", "Lua", "LuaApi.h")

# Types every page may name, which have no page of their own
BUILTIN_TYPES = {
    "any", "boolean", "function", "integer", "nil", "number", "string", "table", "thread", "userdata", "self", "fun",
}


@dataclass
class Param:
    name: str
    type: str
    optional: bool
    description: str


@dataclass
class Return:
    type: str
    description: str


@dataclass
class Function:
    owner: str  # The table the function is declared on, or "" for a global function
    name: str
    separator: str  # ":" for a method, "." for a function of the table
    arguments: list
    description: list
    params: list = field(default_factory=list)
    returns: list = field(default_factory=list)
    overloads: list = field(default_factory=list)


@dataclass
class Field:
    name: str
    type: str
    optional: bool
    description: str


@dataclass
class EnumValue:
    name: str
    value: str
    description: str


@dataclass
class Type:
    kind: str  # "class", "enum" or "globals"
    name: str
    table: str  # The global table the type's functions are declared on ("" when it has none)
    parent: str
    description: list
    source: str  # The definition file, relative to Resources/Engine/Lua, with forward slashes
    fields: list = field(default_factory=list)
    values: list = field(default_factory=list)
    functions: list = field(default_factory=list)

    @property
    def title(self):
        return self.table or self.name


@dataclass
class Definition:
    source: str
    types: list = field(default_factory=list)

    @property
    def folder(self):
        return os.path.dirname(self.source)

    @property
    def stem(self):
        return os.path.splitext(os.path.basename(self.source))[0]

    @property
    def page(self):
        return f"{self.folder}/{self.stem}.md" if self.folder else f"{self.stem}.md"


def split_type(text):
    """Splits "<type> <rest>" where the type may hold spaces inside (), <>, {} and [], and fun(...): returns"""
    depth = 0
    i = 0
    while i < len(text):
        c = text[i]
        if c in "(<{[":
            depth += 1
        elif c in ")>}]":
            depth -= 1
        elif c == " " and depth == 0:
            # "fun(a: x): y" goes on after the colon that follows a closing parenthesis
            if text[i - 1] == ":" and text[: i - 1].rstrip().endswith(")"):
                i += 1
                continue
            if text[i:].startswith(" |") or text[i - 1] == "|":
                i += 1
                continue
            break
        i += 1
    return text[:i].strip(), text[i:].strip()


def parse_name_type(text):
    name, _, rest = text.strip().partition(" ")
    optional = name.endswith("?")
    type_text, description = split_type(rest.strip())
    return name.rstrip("?"), type_text, optional, description


FUNCTION = re.compile(r"^function\s+(?:([A-Za-z_][\w]*)([:.]))?([A-Za-z_][\w]*)\s*\(([^)]*)\)")
TABLE = re.compile(r"^([A-Za-z_][\w]*)\s*=\s*\{\s*\}\s*$")
ENUM_START = re.compile(r"^([A-Za-z_][\w]*)\s*=\s*\{\s*$")
ENUM_VALUE = re.compile(r"^([A-Za-z_][\w]*)\s*=\s*([^,]+?)\s*,?\s*(?:--.*)?$")


def parse_definition(path, source):
    definition = Definition(source)
    pending_description = []
    pending_tags = []
    current_class = None
    class_awaiting_table = None
    enum_awaiting_body = None
    enum_open = None

    def take_description():
        nonlocal pending_description
        lines = pending_description
        pending_description = []
        return lines

    with open(path, encoding="utf-8") as file:
        lines = file.read().splitlines()

    for raw in lines:
        line = raw.strip()

        if enum_open is not None:
            if line.startswith("}"):
                enum_open = None
                pending_description = []
            elif line.startswith("---") and not line.startswith("---@"):
                pending_description.append(line[3:].strip())
            else:
                match = ENUM_VALUE.match(line)
                if match:
                    enum_open.values.append(EnumValue(match.group(1), match.group(2), " ".join(take_description())))
            continue

        if line.startswith("---@"):
            tag, _, rest = line[4:].partition(" ")
            rest = rest.strip()
            if tag == "meta":
                continue
            if tag == "class":
                name, _, parent = rest.partition(":")
                current_class = Type("class", name.strip(), "", parent.strip(), take_description(), source)
                definition.types.append(current_class)
                class_awaiting_table = current_class
                pending_tags = []
            elif tag == "enum":
                enum_type = Type("enum", rest.split()[0], rest.split()[0], "", take_description(), source)
                definition.types.append(enum_type)
                enum_awaiting_body = enum_type
                current_class = None
                pending_tags = []
            elif tag == "field" and current_class is not None and not pending_tags:
                name, type_text, optional, description = parse_name_type(rest)
                extra = " ".join(take_description())
                text = " ".join(filter(None, [extra, description]))
                current_class.fields.append(Field(name, type_text, optional, text))
            else:
                pending_tags.append((tag, rest))
            continue

        if line.startswith("---"):
            pending_description.append(line[3:].strip())
            continue

        match = FUNCTION.match(line)
        if match:
            owner, separator, name, arguments = match.groups()
            names = [a.strip() for a in arguments.split(",") if a.strip()]
            function = Function(owner or "", name, separator or "", names, take_description())
            for tag, rest in pending_tags:
                if tag == "param":
                    function.params.append(Param(*parse_name_type(rest)))
                elif tag == "return":
                    type_text, description = split_type(rest)
                    function.returns.append(Return(type_text, description))
                elif tag == "overload":
                    function.overloads.append(rest)
            pending_tags = []
            definition.types.append(function)  # Placed on its type once every file is read
            current_class = None
            continue

        match = TABLE.match(line)
        if match and class_awaiting_table is not None:
            class_awaiting_table.table = match.group(1)
            class_awaiting_table = None
            continue

        match = ENUM_START.match(line)
        if match and enum_awaiting_body is not None:
            enum_open = enum_awaiting_body
            enum_awaiting_body = None
            pending_description = []
            continue

        if not line:
            pending_description = []
            pending_tags = []

    return definition


def read_definitions(folder=DEFINITIONS):
    definitions = []
    for root, _, files in os.walk(folder):
        for name in files:
            if name.endswith(".lua"):
                path = os.path.join(root, name)
                source = os.path.relpath(path, folder).replace(os.sep, "/")
                definitions.append(parse_definition(path, source))
    definitions.sort(key=lambda d: (d.folder.lower(), d.stem.lower()))

    # Places each function on the type of the table it is declared on, wherever that type is defined
    by_table = {}
    for definition in definitions:
        for item in definition.types:
            if isinstance(item, Type) and item.table:
                by_table.setdefault(item.table, item)
    for definition in definitions:
        functions = [item for item in definition.types if isinstance(item, Function)]
        definition.types = [item for item in definition.types if isinstance(item, Type)]
        for function in functions:
            owner = by_table.get(function.owner) if function.owner else None
            if owner is None:
                key = function.owner or ""
                owner = next((t for t in definition.types if t.kind == "globals" and t.table == key), None)
                if owner is None:
                    name = function.owner or "Global functions"
                    owner = Type("globals", name, function.owner, "", [], definition.source)
                    definition.types.append(owner)
                    if function.owner:
                        by_table[function.owner] = owner
            owner.functions.append(function)
    return definitions


def api_version():
    try:
        with open(API_HEADER, encoding="utf-8") as file:
            text = file.read()
    except OSError:
        return None
    major = re.search(r"kVersionMajor\s*=\s*(\d+)", text)
    minor = re.search(r"kVersionMinor\s*=\s*(\d+)", text)
    return f"{major.group(1)}.{minor.group(1)}" if major and minor else None


class Writer:
    def __init__(self, definitions):
        self.definitions = definitions
        # Every type name and table name, to the page and the anchor that describe it
        self.targets = {}
        for definition in definitions:
            for item in definition.types:
                anchor = slug(item.title)
                for key in {item.name, item.table} - {""}:
                    self.targets.setdefault(key, (definition.page, anchor))

    def link_manual(self, text, page):
        """Links each mention of a page of the manual (Docs/Audio.md) to that page"""
        def replace(match):
            if not os.path.exists(os.path.join(REPO_ROOT, "Docs", match.group(1) + ".md")):
                return match.group(0)
            return f"[{match.group(0)}]({relative(page, MANUAL + '/' + match.group(1) + '.md')})"
        return re.sub(r"\bDocs/([A-Za-z]+)\.md", replace, text)

    def link_type(self, type_text, page):
        """The type, with each name of a type that has a page linked to it"""
        out = []
        for token in re.split(r"([A-Za-z_][\w.]*)", type_text):
            target = self.targets.get(token) if token and token not in BUILTIN_TYPES else None
            if target is None:
                out.append(escape(token))
                continue
            target_page, anchor = target
            href = relative(page, target_page)
            if target_page == page:
                href = ""
            out.append(f"[{escape(token)}]({href}#{anchor})")
        return "".join(out)

    def signature(self, item, function):
        params = {p.name: p for p in function.params}
        arguments = []
        for argument in function.arguments:
            param = params.get(argument)
            if argument == "...":
                arguments.append("...")
            elif param:
                arguments.append(f"{argument}{'?' if param.optional else ''}: {param.type}")
            else:
                arguments.append(argument)
        owner = f"{function.owner}{function.separator}" if function.owner else ""
        text = f"{owner}{function.name}({', '.join(arguments)})"
        returns = [r.type for r in function.returns]
        if returns:
            text += ": " + ", ".join(returns)
        lines = [text]
        for overload in function.overloads:
            line = overload_signature(function, overload)
            if line not in lines:
                lines.append(line)
        return lines

    def write_type(self, item, page, main):
        level = "##" if main else "###"
        out = [] if main else [f"## {item.title}", ""]
        meta = []
        if item.kind == "enum":
            meta.append("Enumeration")
        if item.parent:
            meta.append(f"Inherits {self.link_type(item.parent, page)}")
        if meta:
            out += ["*" + " · ".join(meta) + "*", ""]
        description = self.link_manual(paragraphs(item.description), page)
        if description:
            out += [description, ""]

        if item.values:
            described = any(value.description for value in item.values)
            out += ["| Value | Number |" + (" Description |" if described else ""),
                    "| --- | --- |" + (" --- |" if described else "")]
            for value in item.values:
                row = f"| `{item.title}.{value.name}` | {value.value} |"
                if described:
                    row += f" {escape(value.description).replace('|', '&#124;')} |"
                out.append(row)
            out.append("")

        if item.fields:
            out += [f"{level} Fields", ""]
            for f in item.fields:
                optional = " (optional)" if f.optional else ""
                description = f": {escape(f.description)}" if f.description else ""
                out.append(f"- `{f.name}`, {self.link_type(f.type, page)}{optional}{description}")
            out.append("")

        if item.functions:
            out += [f"{level} Functions", ""]
        for function in item.functions:
            heading = f"{item.title}{function.separator}{function.name}" if function.owner else function.name
            out += [f"{level}# {escape(heading)}", "", "```lua"] + self.signature(item, function) + ["```", ""]
            description = self.link_manual(paragraphs(function.description), page)
            if description:
                out += [description, ""]
            rows = []
            for p in function.params:
                optional = " (optional)" if p.optional else ""
                text = f": {escape(p.description)}" if p.description else ""
                rows.append(f"- `{p.name}`, {self.link_type(p.type, page)}{optional}{text}")
            for r in function.returns:
                text = f": {escape(r.description)}" if r.description else ""
                rows.append(f"- Returns {self.link_type(r.type, page)}{text}")
            if rows:
                out += rows + [""]
        return out

    def write_page(self, definition, repo_url):
        page = definition.page
        main = next((t for t in definition.types if t.title == definition.stem), None)
        out = [f"# {definition.stem}", ""]
        source = f"Resources/Engine/Lua/{definition.source}"
        out += [f"Generated from [`{source}`]({repo_url}/blob/main/{source}), the definition file a Lua language "
                "server reads.", ""]
        types = sorted(definition.types, key=lambda t: (t is not main, t.kind == "enum"))
        for item in types:
            out += self.write_type(item, page, item is main)
        return "\n".join(out).rstrip() + "\n"

    def write_index(self, version):
        out = ["# Lua API", ""]
        intro = "The types, functions and enumerations the engine gives to Lua scripts"
        if version:
            intro += f", at version {version} of the API (`Application.GetApiVersion()`)"
        out += [intro + ". Each page is generated from a definition file of `Resources/Engine/Lua`; point a Lua "
                "language server at that folder to get the same descriptions as completion in your editor.", ""]
        out += ["How scripts are run, and what the versions promise, is explained in the manual's "
                f"[Scripting]({MANUAL}/Scripting.md) page.", ""]
        folders = {}
        for definition in self.definitions:
            folders.setdefault(definition.folder, []).append(definition)
        for folder, definitions in folders.items():
            out += [f"## {folder or 'Globals'}", "", "| Type | Description |", "| --- | --- |"]
            for definition in definitions:
                main = next((t for t in definition.types if t.title == definition.stem), None)
                described = [main] if main is not None and main.description else []
                described += [t for t in definition.types if t.description and t is not main]
                summary = escape(first_sentence(described[0].description)) if described else ""
                others = [t.title for t in definition.types if t is not main and t.kind != "globals"]
                if others:
                    summary += (". " if summary else "") + "Also " + ", ".join(f"`{name}`" for name in others)
                summary = self.link_manual(summary, "index.md").replace("|", "&#124;")
                out.append(f"| [{escape(definition.stem)}]({definition.page}) | {summary} |")
            out.append("")
        return "\n".join(out).rstrip() + "\n"


def overload_signature(function, overload):
    match = re.match(r"fun\((.*)\)(?:\s*:\s*(.+))?$", overload.strip())
    if not match:
        return overload
    arguments, returns = match.groups()
    parts = [a.strip() for a in split_arguments(arguments)]
    separator = function.separator
    if parts and parts[0].startswith("self"):
        parts = parts[1:]
        separator = ":"
    owner = f"{function.owner}{separator}" if function.owner else ""
    text = f"{owner}{function.name}({', '.join(parts)})"
    return text + (f": {returns.strip()}" if returns else "")


def split_arguments(text):
    parts, depth, current = [], 0, ""
    for c in text:
        if c in "(<{[":
            depth += 1
        elif c in ")>}]":
            depth -= 1
        if c == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += c
    if current.strip():
        parts.append(current)
    return parts


def paragraphs(lines):
    out, current = [], []
    for line in lines:
        if line:
            current.append(line)
        elif current:
            out.append(" ".join(current))
            current = []
    if current:
        out.append(" ".join(current))
    return "\n\n".join(escape(p) for p in out)


def first_sentence(lines):
    text = " ".join(line for line in lines if line)
    match = re.match(r"(.+?\.)(\s|$)", text)
    return (match.group(1) if match else text).rstrip(".")


def escape(text):
    """Escapes what Markdown would read as HTML or emphasis outside code spans"""
    out = []
    for i, part in enumerate(re.split(r"(`[^`]*`)", text)):
        if i % 2:
            out.append(part)
        else:
            out.append(part.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace("*", "\\*")
                       .replace("_", "\\_"))
    return "".join(out)


def slug(text):
    text = re.sub(r"[^\w\- ]", "", text.lower()).strip()
    return re.sub(r"\s+", "-", text)


def relative(from_page, to_page):
    return os.path.relpath(to_page, os.path.dirname(from_page) or ".").replace(os.sep, "/")


def generate(output, repo_url=REPO_URL):
    """Writes the pages into output and returns the navigation: (folder, [(title, page)])"""
    definitions = read_definitions()
    writer = Writer(definitions)
    os.makedirs(output, exist_ok=True)
    with open(os.path.join(output, "index.md"), "w", encoding="utf-8", newline="\n") as file:
        file.write(writer.write_index(api_version()))
    navigation = {}
    for definition in definitions:
        path = os.path.join(output, definition.page)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as file:
            file.write(writer.write_page(definition, repo_url))
        title = next((t.title for t in definition.types if t.title == definition.stem), definition.stem)
        navigation.setdefault(definition.folder or "Globals", []).append((title, definition.page))
    return list(navigation.items()), definitions


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: python Tools/Docs/lua_api.py <output folder>")
    navigation, definitions = generate(sys.argv[1])
    types = sum(len(d.types) for d in definitions)
    print(f"{len(definitions)} definition files, {types} types, written to {sys.argv[1]}")
