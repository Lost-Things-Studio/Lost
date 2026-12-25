# The documentation site

The site at <https://lost-things-studio.github.io/Lost/> and the repository's wiki are made from the Markdown files of
the repository, at each change of `main`, by the `Docs` workflow (`.github/workflows/docs.yml`). Nothing is written for
them alone but this folder:

| File | What it is |
| --- | --- |
| `index.md` | The site's home page |
| `mkdocs.yml` | The site's settings: theme, Markdown extensions; the navigation is written in place of its `# NAV` line |
| `stylesheets/lost.css` | Lost's colours |
| `requirements.txt` | What builds the site, at the versions it is checked with |

The pages come from where they are written, and keep the links that work on GitHub:

| Pages | From |
| --- | --- |
| Tutorials | `Docs/Tutorials/`, in the order of its README's table |
| Manual | `Docs/`, in the order of its README's table |
| Examples | `Examples/README.md` and each example's README |
| Lua API | Generated from the definition files of `Resources/Engine/Lua` by `Tools/Docs/lua_api.py` |
| UI library | `Resources/Engine/Libraries/UI/Docs/` |
| Project | `ROADMAP.md`, `CHANGELOG.md`, `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md` |

`Tools/Docs/build_site.py` puts them together: it copies each page into the site's layout, points each link at the
page or the image it names, links any other file of the repository to GitHub, and stops on a link to nothing. A new page
of the manual or a new tutorial needs only its row in its README's table.

## Building it

With Python 3.10 or later, from the root of the repository:

```sh
python -m venv Build/DocsVenv
Build/DocsVenv/bin/pip install -r Docs/Site/requirements.txt    # Build\DocsVenv\Scripts\pip on Windows
python Tools/Docs/build_site.py
Build/DocsVenv/bin/mkdocs serve -f Build/Site/mkdocs.yml        # or: mkdocs build --strict -f Build/Site/mkdocs.yml
```

`mkdocs serve` shows the site at <http://127.0.0.1:8000/>; run `build_site.py` again after an edit. The workflow runs
`mkdocs build --strict` on every pull request, which fails on a broken link or anchor.

`python Tools/Docs/build_site.py --wiki Build/Wiki` writes the same pages for the wiki, under flat names, with its
sidebar and footer. On `main`, the workflow pushes them to the wiki's repository: edit the files here, not the wiki,
whose pages are replaced at each change.
