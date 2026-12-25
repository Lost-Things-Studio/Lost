"""
Assembles the documentation site, or the GitHub wiki that mirrors it, from the repository's Markdown files.

The pages stay where they are written: the manual in Docs/, the tutorials in Docs/Tutorials/, the examples' READMEs,
the files at the root, the UI library's Docs/, and the Lua API reference generated from Resources/Engine/Lua. Their
links stay the repository's, so they work on GitHub too: this script copies the pages into the layout of the site,
points each link at the page or the image it names, links what is not a page to GitHub, and fails on a link to
nothing.

    python Tools/Docs/build_site.py                      # Build/Site, then: mkdocs build -f Build/Site/mkdocs.yml
    python Tools/Docs/build_site.py --wiki Build/Wiki    # the same pages, flattened for the wiki

Only the standard library is needed; MkDocs is needed to build the site from Build/Site (see Docs/Site/README.md).
"""

import argparse
import json
import os
import posixpath
import re
import shutil
import sys
import tempfile
from urllib.parse import quote, unquote

sys.dont_write_bytecode = True  # No __pycache__ left in Tools/Docs
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lua_api  # noqa: E402

REPO_ROOT = lua_api.REPO_ROOT
REPO_URL = lua_api.REPO_URL
RAW_URL = "https://raw.githubusercontent.com/Lost-Things-Studio/Lost/main"
WIKI_URL = REPO_URL + "/wiki"
SITE_URL = "https://lost-things-studio.github.io/Lost/"
IMAGES = {".png", ".jpg", ".jpeg", ".svg", ".gif", ".webp"}
MARKER = ".build_site"  # Marks a folder this script made, which it may empty and write again

# Folders a link may name, and the page that stands for each
FOLDER_PAGES = {
    "Docs": "manual/index.md",
    "Docs/Tutorials": "tutorials/index.md",
    "Examples": "examples/index.md",
    "Resources/Engine/Lua": "lua-api/index.md",
    "Resources/Engine/Libraries/UI/Docs": "ui-library/index.md",
}

# The pages of the root folder, in the Project section
PROJECT_PAGES = [
    ("Roadmap", "ROADMAP.md", "project/roadmap.md"),
    ("Changelog", "CHANGELOG.md", "project/changelog.md"),
    ("Contributing", "CONTRIBUTING.md", "project/contributing.md"),
    ("Code of conduct", "CODE_OF_CONDUCT.md", "project/code-of-conduct.md"),
]

LINK = re.compile(r"(!?\[(?:[^\[\]]|\[[^\[\]]*\])*\])\((<[^>]*>|[^()\s]+)(\s+\"[^\"]*\")?\)")
HTML_LINK = re.compile(r"(<(?:img|a|source)\b[^>]*?\b(?:src|href)=\")([^\"]+)(\")")
CODE_SPAN = re.compile(r"(`+)(?:(?!\1)[\s\S])+?\1")
FENCE = re.compile(r"^\s*(```|~~~)")
LIST_ITEM = re.compile(r"^(\s*)([-*+]|\d+[.)])\s+\S")
TABLE_ROW = re.compile(r"^\s*\|")
HEADING = re.compile(r"^#\s+(.+?)\s*$", re.MULTILINE)
ABSOLUTE = re.compile(r"^(?:[a-z][a-z0-9+.-]*:|//)", re.IGNORECASE)


def read(path):
    with open(os.path.join(REPO_ROOT, path), encoding="utf-8") as file:
        return file.read()


def relative(from_page, to_page):
    return posixpath.relpath(to_page, posixpath.dirname(from_page) or ".")


def title_of(text, fallback):
    match = HEADING.search(text)
    return match.group(1).strip() if match else fallback


def plain(text):
    """Markdown inline text as words: links, emphasis and code marks removed"""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", text)
    return re.sub(r"[`*_]", "", text).strip()


def split_code(text):
    """The text in chunks, each (is_code, chunk): fenced blocks are code, and so is nothing else"""
    chunks, current, fence = [], [], None
    for line in text.split("\n"):
        match = FENCE.match(line)
        if fence is None and match:
            if current:
                chunks.append((False, "\n".join(current)))
            current, fence = [line], match.group(1)
        elif fence is not None:
            current.append(line)
            if line.strip().startswith(fence):
                chunks.append((True, "\n".join(current)))
                current, fence = [], None
        else:
            current.append(line)
    if current:
        chunks.append((fence is not None, "\n".join(current)))
    return chunks


def map_links(text, replace):
    """The text with the target of every link and image, outside code, replaced by replace(target, is_image)"""
    out = []
    for is_code, chunk in split_code(text):
        if not is_code:
            spans = [m.span() for m in CODE_SPAN.finditer(chunk)]

            def in_code(position):
                return any(start <= position < end for start, end in spans)

            def markdown(match):
                if in_code(match.start()):
                    return match.group(0)
                target = match.group(2)
                bare = target[1:-1] if target.startswith("<") else target
                text = LINK.sub(markdown, match.group(1))  # An image inside a link
                return f"{text}({replace(bare, text.startswith('!'))}{match.group(3) or ''})"

            def html(match):
                if in_code(match.start()):
                    return match.group(0)
                return match.group(1) + replace(match.group(2), match.group(1).startswith("<img")) + match.group(3)

            chunk = LINK.sub(markdown, chunk)
            spans = [m.span() for m in CODE_SPAN.finditer(chunk)]
            chunk = HTML_LINK.sub(html, chunk)
        out.append(chunk)
    return "\n".join(out)


def separate_blocks(text):
    """
    A blank line before each list and table that follows a paragraph, and before a list item that follows a paragraph
    or a code block of the item before it: GitHub starts them without one, Python-Markdown does not
    """
    out, previous, in_list, loose = [], "", False, False
    for is_code, chunk in split_code(text):
        if is_code:
            out.append(chunk)
            previous = chunk.split("\n")[-1]
            continue
        lines = []
        for line in chunk.split("\n"):
            if LIST_ITEM.match(line):
                after_text = previous.strip() and not LIST_ITEM.match(previous) and not TABLE_ROW.match(previous)
                if after_text and (not in_list or loose):
                    lines.append("")
                in_list, loose = True, False
            elif TABLE_ROW.match(line):
                if previous.strip() and not TABLE_ROW.match(previous):
                    lines.append("")
            elif not line.strip():
                loose = in_list
            elif not line.startswith((" ", "\t")) and (not previous.strip() or line.startswith("#")):
                in_list = loose = False
            lines.append(line)
            previous = line
        out.append("\n".join(lines))
    return "\n".join(out)


class Site:
    def __init__(self):
        self.sources = {}  # Repository path of a page: its site path
        self.pages = {}  # Site path: the page's Markdown
        self.titles = {}  # Site path: the page's title
        self.assets = {}  # Site path of an image: its repository path
        self.errors = []
        self.lua_navigation = []

    # The pages

    def collect(self):
        self.sources["Docs/Site/index.md"] = "index.md"
        self.sources["Docs/README.md"] = "manual/index.md"
        for name in sorted(os.listdir(os.path.join(REPO_ROOT, "Docs"))):
            if name.endswith(".md") and name != "README.md":
                self.sources[f"Docs/{name}"] = f"manual/{name}"
        for name in sorted(os.listdir(os.path.join(REPO_ROOT, "Docs", "Tutorials"))):
            if name.endswith(".md"):
                site = "tutorials/index.md" if name == "README.md" else f"tutorials/{name}"
                self.sources[f"Docs/Tutorials/{name}"] = site
        self.sources["Examples/README.md"] = "examples/index.md"
        for name in sorted(os.listdir(os.path.join(REPO_ROOT, "Examples"))):
            if os.path.isfile(os.path.join(REPO_ROOT, "Examples", name, "README.md")):
                self.sources[f"Examples/{name}/README.md"] = f"examples/{name}.md"
        for _, source, site in PROJECT_PAGES:
            self.sources[source] = site
        ui_docs = "Resources/Engine/Libraries/UI/Docs"
        for name in sorted(os.listdir(os.path.join(REPO_ROOT, ui_docs))):
            if name.endswith(".md"):
                self.sources[f"{ui_docs}/{name}"] = f"ui-library/{name}"

        # The Lua API reference, generated
        with tempfile.TemporaryDirectory() as folder:
            self.lua_navigation, definitions = lua_api.generate(folder)
            for definition in definitions:
                self.sources[f"Resources/Engine/Lua/{definition.source}"] = f"lua-api/{definition.page}"
            for root, _, files in os.walk(folder):
                for name in files:
                    path = os.path.join(root, name)
                    site = "lua-api/" + os.path.relpath(path, folder).replace(os.sep, "/")
                    with open(path, encoding="utf-8") as file:
                        self.pages[site] = file.read()
                    self.titles[site] = title_of(self.pages[site], name)

        for source, site in self.sources.items():
            if source.endswith(".md"):
                text = separate_blocks(read(source))
                self.pages[site] = self.rewrite(text, source, site)
                self.titles[site] = title_of(text, posixpath.basename(site))
        self.pages["ui-library/index.md"] = self.ui_index()
        self.titles["ui-library/index.md"] = "UI library"
        self.titles["index.md"] = "Home"

    def ui_index(self):
        out = ["# UI library", "",
               "The engine ships a UI library in Lua, built on canvases: panels, labels, buttons, text entries, "
               "scrolling, layouts and panels in the 3D world. Its entry point, "
               f"[`Init.lua`]({REPO_URL}/blob/main/Resources/Engine/Libraries/UI/Init.lua), and each panel's file in "
               f"[`Panels`]({REPO_URL}/tree/main/Resources/Engine/Libraries/UI/Panels) describe what they offer; the "
               "[Menus and UI](../tutorials/MenusAndUI.md) tutorial builds a menu with it. These pages say more:", "",
               "| Page | What it covers |", "| --- | --- |"]
        for source, site in self.sources.items():
            if site.startswith("ui-library/"):
                text = read(source)
                body = HEADING.sub("", text, count=1).strip().split("\n\n")[0]
                summary = re.split(r"(?<=[.:])\s", " ".join(body.split()), maxsplit=1)[0].rstrip(".:")
                title = title_of(text, site).replace("UI library: ", "")
                out.append(f"| [{title[0].upper() + title[1:]}]({posixpath.basename(site)}) | {plain(summary)} |")
        return "\n".join(out) + "\n"

    # Links

    def page_of(self, repo_path):
        if repo_path in self.sources and self.sources[repo_path].endswith(".md"):
            return self.sources[repo_path]
        if repo_path in FOLDER_PAGES:
            return FOLDER_PAGES[repo_path]
        readme = posixpath.join(repo_path, "README.md")
        return self.sources.get(readme)

    def rewrite(self, text, source, site):
        def replace(target, is_image):
            if ABSOLUTE.match(target) or target.startswith("#"):
                return target
            path, _, fragment = target.partition("#")
            fragment = "#" + fragment if fragment else ""
            repo_path = posixpath.normpath(posixpath.join(posixpath.dirname(source), unquote(path)))
            if repo_path.startswith("../") or repo_path == "..":
                self.errors.append(f"{source}: the link {target} leaves the repository")
                return target
            page = self.page_of(repo_path)
            if page is not None:
                return relative(site, page) + fragment
            full = os.path.join(REPO_ROOT, repo_path)
            if not os.path.exists(full):
                self.errors.append(f"{source}: the link {target} names nothing")
                return target
            if os.path.isfile(full) and os.path.splitext(repo_path)[1].lower() in IMAGES:
                asset = "assets/" + repo_path
                self.assets[asset] = repo_path
                return relative(site, asset) + fragment
            kind = "tree" if os.path.isdir(full) else "blob"
            return f"{REPO_URL}/{kind}/main/{quote(repo_path)}{fragment}"
        return map_links(text, replace)

    # Navigation

    def index_order(self, source):
        """The pages an index page's table links to, in its order: (title, site path)"""
        site = self.sources[source]
        out = []
        for line in self.pages[site].split("\n"):
            if not line.startswith("|"):
                continue
            match = re.search(r"(?<!!)\[([^\]]+)\]\(([^)#\s]+)", line)
            if match and not ABSOLUTE.match(match.group(2)):
                target = posixpath.normpath(posixpath.join(posixpath.dirname(site), match.group(2)))
                if target in self.pages and target not in (page for _, page in out):
                    out.append((plain(match.group(1)), target))
        return out

    def section(self, index, prefix, source=None):
        """An index page, then the pages its table lists, then the section's other pages by title"""
        listed = self.index_order(source) if source else []
        others = sorted((p for p in self.pages if p.startswith(prefix) and p != index and
                         p not in (page for _, page in listed)), key=lambda p: self.titles[p].lower())
        return [index] + listed + [(self.titles[p], p) for p in others]

    def navigation(self):
        nav = [("Home", "index.md"),
               ("Tutorials", self.section("tutorials/index.md", "tutorials/", "Docs/Tutorials/README.md")),
               ("Manual", self.section("manual/index.md", "manual/", "Docs/README.md")),
               ("Examples", self.section("examples/index.md", "examples/", "Examples/README.md"))]
        lua = ["lua-api/index.md"]
        for folder, entries in self.lua_navigation:
            lua.append((folder, [(title, "lua-api/" + page) for title, page in entries]))
        nav.append(("Lua API", lua))
        nav.append(("UI library", self.section("ui-library/index.md", "ui-library/")))
        nav.append(("Project", [(title, site) for title, _, site in PROJECT_PAGES]))
        return nav

    # Output

    def write_site(self, output):
        docs = os.path.join(output, "docs")
        prepare(output)
        for site, text in self.pages.items():
            write(os.path.join(docs, site), text)
        for site, repo_path in self.assets.items():
            copy(repo_path, os.path.join(docs, site))
        copy("Docs/Images/lost-mark.svg", os.path.join(docs, "assets", "lost-mark.svg"))
        copy("Resources/Engine/Textures/Lost.png", os.path.join(docs, "assets", "favicon.png"))
        for name in os.listdir(os.path.join(REPO_ROOT, "Docs", "Site", "stylesheets")):
            copy(f"Docs/Site/stylesheets/{name}", os.path.join(docs, "stylesheets", name))

        lines = ["nav:"]

        def add(entries, depth):
            for entry in entries:
                pad = "  " * depth + "- "
                if isinstance(entry, str):
                    lines.append(pad + entry)
                elif isinstance(entry[1], list):
                    lines.append(f"{pad}{json.dumps(entry[0])}:")
                    add(entry[1], depth + 2)
                else:
                    lines.append(f"{pad}{json.dumps(entry[0])}: {entry[1]}")
        add(self.navigation(), 1)
        template = read("Docs/Site/mkdocs.yml")
        if "\n# NAV\n" not in template + "\n":
            sys.exit("Docs/Site/mkdocs.yml has no # NAV line for the navigation")
        write(os.path.join(output, "mkdocs.yml"), (template.rstrip("\n") + "\n").replace("# NAV\n", "\n".join(lines) +
                                                                                         "\n"))

    def navigation_titles(self):
        """The title the navigation gives each page: a section's name for its index"""
        titles = {}

        def walk(entries, section):
            for entry in entries:
                if isinstance(entry, str):
                    titles[entry] = section
                elif isinstance(entry[1], list):
                    walk(entry[1], entry[0])
                else:
                    titles[entry[1]] = entry[0]
        walk(self.navigation(), "")
        return titles

    def wiki_names(self):
        names = {}
        titles = self.navigation_titles()
        for site in self.pages:
            title = titles.get(site) or self.titles[site]
            if site == "index.md":
                name = "Home"
            elif site.startswith("lua-api/") and site != "lua-api/index.md":
                name = "Lua " + title
            elif site.startswith("ui-library/") and site != "ui-library/index.md":
                name = "UI library " + title.replace("UI library: ", "")
            elif site.startswith("examples/") and site != "examples/index.md":
                name = "Example " + title
            else:
                name = title
            name = re.sub(r"[^\w\-]+", "-", name.replace("&", "and")).strip("-")
            if name in names.values():
                self.errors.append(f"two wiki pages would be named {name}: {site} and "
                                   f"{next(s for s, n in names.items() if n == name)}")
            names[site] = name
        return names

    def write_wiki(self, output):
        names = self.wiki_names()
        if self.errors:
            return
        prepare(output)
        for site, text in self.pages.items():
            write(os.path.join(output, names[site] + ".md"), self.wiki_page(site, text, names))

        out = []
        for entry in self.navigation():
            title, target = entry
            if isinstance(target, str):
                out += [f"**[{title}]({WIKI_URL}/{names[target]})**", ""]
                continue
            index = target[0] if isinstance(target[0], str) else None
            out.append(f"**[{title}]({WIKI_URL}/{names[index]})**" if index else f"**{title}**")
            if title != "Lua API":
                out.append("")
                out += [f"- [{item[0]}]({WIKI_URL}/{names[item[1]]})" for item in target if not isinstance(item, str)]
            out.append("")
        write(os.path.join(output, "_Sidebar.md"), "\n".join(out).rstrip() + "\n")
        write(os.path.join(output, "_Footer.md"),
              f"This wiki is generated from the repository's [documentation]({REPO_URL}/tree/main/Docs) at each change "
              f"of `main`: edit the files there, not these pages. The same pages make the [site]({SITE_URL}).\n")

    def wiki_page(self, site, text, names):
        def replace(target, is_image):
            if ABSOLUTE.match(target) or target.startswith("#"):
                return target
            path, _, fragment = target.partition("#")
            resolved = posixpath.normpath(posixpath.join(posixpath.dirname(site), path))
            if resolved in self.assets:
                fragment = {"only-dark": "gh-dark-mode-only", "only-light": "gh-light-mode-only"}.get(fragment,
                                                                                                   fragment)
                return f"{RAW_URL}/{quote(self.assets[resolved])}" + ("#" + fragment if fragment else "")
            if resolved in names:
                return f"{WIKI_URL}/{names[resolved]}" + ("#" + fragment if fragment else "")
            self.errors.append(f"wiki page of {site}: the link {target} names nothing")
            return target

        text = re.sub(r"\A---\n.*?\n---\n", "", text, flags=re.DOTALL)
        text = map_links(text, replace)
        text = re.sub(r"\)\{[^}\n]*\}|\)\s\{\s*[.#\w][^}\n]*\}", ")", text)  # attr_list, which GitHub shows as text
        text = re.sub(r"^\s*</?div\b[^>]*>\s*\n", "", text, flags=re.MULTILINE)
        text = re.sub(r"\A\s*#\s+[^\n]*\n+", "", text)  # The wiki shows the page's name as its title
        return text.lstrip("\n")


def prepare(output):
    """An empty output folder: one this script made before is emptied, any other must be empty"""
    if os.path.isdir(output) and os.listdir(output):
        if not os.path.exists(os.path.join(output, MARKER)):
            sys.exit(f"{output} is not empty, and was not made by this script: give another folder")
        for name in os.listdir(output):
            path = os.path.join(output, name)
            shutil.rmtree(path) if os.path.isdir(path) and not os.path.islink(path) else os.remove(path)
    os.makedirs(output, exist_ok=True)
    write(os.path.join(output, MARKER), "Made by Tools/Docs/build_site.py, which empties this folder on each run\n")


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.write(text)


def copy(repo_path, destination):
    os.makedirs(os.path.dirname(destination), exist_ok=True)
    shutil.copyfile(os.path.join(REPO_ROOT, repo_path), destination)


def main():
    parser = argparse.ArgumentParser(description="Assembles the documentation site, or the wiki that mirrors it")
    parser.add_argument("--site", help="the folder for mkdocs.yml and docs/ (Build/Site when no --wiki is given)")
    parser.add_argument("--wiki", help="the folder for the wiki's pages")
    arguments = parser.parse_args()
    if not arguments.site and not arguments.wiki:
        arguments.site = os.path.join(REPO_ROOT, "Build", "Site")

    site = Site()
    site.collect()
    if not site.errors and arguments.site:
        site.write_site(arguments.site)
    if not site.errors and arguments.wiki:
        site.write_wiki(arguments.wiki)
    if site.errors:
        print("\n".join(site.errors), file=sys.stderr)
        sys.exit(f"{len(site.errors)} broken links")
    print(f"{len(site.pages)} pages and {len(site.assets)} images"
          + (f", site in {arguments.site}" if arguments.site else "")
          + (f", wiki in {arguments.wiki}" if arguments.wiki else ""))


if __name__ == "__main__":
    main()
