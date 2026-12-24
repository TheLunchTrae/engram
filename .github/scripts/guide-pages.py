#!/usr/bin/env python3
"""Checks what `zensical build --strict` leaves unchecked in the user guide.

    guide-pages.py

Run it in the repository root after the build. Zensical checks a link only
when it is the relative path of a Markdown file or an image, or a heading of
the same page, and does not check the navigation. This script reads the built
site, so it sees every link however the page wrote it, the navigation's links
included. It fails, and names each problem, when:

- `nav` in docs/zensical.toml and the pages in docs/user/ are not the same
  set, so that the navigation leads to every page;
- a link, or a file that a page loads, points inside the site at a file or a
  heading that is not there, by a path or by the site's full address;
- a page or a style sheet names a file on another site for the browser to
  load, a script written into a page names another site, or a page has what
  makes the theme's script ask another site: see ASKS;
- a script of the guide asks for an element by an id that no page has, as
  after the heading it fills in under is renamed.

The addresses beta.json and beta/ are the beta set's. The Build workflow adds
them to the site after this check, which follows no link to them.

What a script does when it runs is not checked: only what the built files
name.
"""

import pathlib
import posixpath
import re
import sys
import tomllib
from html.parser import HTMLParser
from urllib.parse import unquote, urlsplit

CONFIG = pathlib.Path("docs/zensical.toml")
GUIDE = pathlib.Path("docs/user")
SITE = pathlib.Path("docs/site")

# What a browser fetches by itself: these attributes of these tags, and the
# `href` of a `link` whose `rel` is one of LOADING. An `a` is only followed
# when the reader selects it.
LOADS = {
    "src": {"script", "img", "iframe", "source", "video", "audio", "embed", "track", "input"},
    "srcset": {"img", "source"},
    "poster": {"video"},
    "data": {"object"},
}
LOADING = {"stylesheet", "icon", "preload", "modulepreload", "prefetch", "preconnect", "dns-prefetch", "manifest"}
# A class that makes the theme's script ask another site.
ASKS = {
    "mermaid": "a Mermaid diagram, which the theme draws with a script from another site",
    "glightbox": "an image that opens in a lightbox, which the theme loads from another site",
    "pyodide": "a code block that runs in the page, which the theme runs with scripts from another site",
    "md-source": "the repository's box, for which the theme asks GitHub on every visit: remove repo_url",
}
# The address of a file that a style sheet loads, when it names a site.
SHEET = re.compile(r"""(?:url\(\s*|@import\s+)["']?((?:https?:)?//[^\s"')]+)""", re.IGNORECASE)
# An address that names a site, in a script written into a page.
NAMED = re.compile(r"""https?://[^\s"'<>)\\]+""", re.IGNORECASE)

# The id of an element that a script of the guide asks a page for.
WANTED = re.compile(r"""getElementById\(\s*["']([^"']+)["']\s*\)""")

FOLLOWS, LOADS_IT, NAMES_IT = None, "loads", "has a script that names"


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()
        self.classes = set()
        self.links = []  # (address, FOLLOWS, LOADS_IT or NAMES_IT)
        self.written = None  # the `style` or `script` whose text comes next

    def handle_starttag(self, tag, attrs):
        attrs = {name: value or "" for name, value in attrs}
        if attrs.get("id"):
            self.ids.add(attrs["id"])
        if tag == "a" and attrs.get("name"):
            self.ids.add(attrs["name"])
        self.classes.update(attrs.get("class", "").split())
        if tag == "a" and "href" in attrs:
            self.links.append((attrs["href"], FOLLOWS))
        elif tag == "link" and "href" in attrs:
            loads = LOADING & set(attrs.get("rel", "").lower().split())
            self.links.append((attrs["href"], LOADS_IT if loads else FOLLOWS))
        for attribute, tags in LOADS.items():
            if tag in tags and attrs.get(attribute):
                # A srcset is a list of addresses, each with a size after it.
                values = attrs[attribute].split(",") if attribute == "srcset" else [attrs[attribute]]
                self.links += [(value.split()[0], LOADS_IT) for value in values if value.split()]
        self.styled(attrs.get("style", ""))
        if tag in ("style", "script") and "src" not in attrs:
            self.written = tag

    def handle_endtag(self, tag):
        if tag == self.written:
            self.written = None

    def handle_data(self, data):
        if self.written == "style":
            self.styled(data)
        elif self.written == "script":
            self.links += [(address, NAMES_IT) for address in NAMED.findall(data)]

    def styled(self, sheet):
        self.links += [(address, LOADS_IT) for address in SHEET.findall(sheet)]


def nav_pages(entry):
    if isinstance(entry, str):
        if not urlsplit(entry).scheme:
            yield entry
    elif isinstance(entry, list):
        for item in entry:
            yield from nav_pages(item)
    elif isinstance(entry, dict):
        for value in entry.values():
            yield from nav_pages(value)


def navigation():
    problems = []
    nav = tomllib.loads(CONFIG.read_text(encoding="utf-8")).get("project", {}).get("nav")
    if nav is None:
        return [f"{CONFIG}: there is no nav."]
    nav = list(nav_pages(nav))
    pages = {page.relative_to(GUIDE).as_posix() for page in GUIDE.rglob("*.md")}
    for page in sorted(set(nav) - pages):
        problems.append(f"{CONFIG}: nav names {page}, which is not in {GUIDE}/.")
    for page in sorted(pages - set(nav)):
        problems.append(f"{GUIDE}/{page}: the page is not in nav in {CONFIG}.")
    for page in sorted({page for page in nav if nav.count(page) > 1}):
        problems.append(f"{CONFIG}: nav names {page} more than once.")
    return problems


def site():
    built = {}
    for file in sorted(SITE.rglob("*.html")):
        page = Page()
        page.feed(file.read_text(encoding="utf-8"))
        built[file.relative_to(SITE).as_posix()] = page
    if not built:
        return [f"{SITE}/ has no page. Build the guide first."]

    # The site's own address: a link that begins with it is a link inside the
    # site.
    home = urlsplit(tomllib.loads(CONFIG.read_text(encoding="utf-8")).get("project", {}).get("site_url", ""))
    root = home.path.rstrip("/") + "/"

    problems = []
    # What the navigation or the theme does wrong, it does on every page: one
    # line names it.
    said = set()

    def problem(key, text):
        if key not in said:
            said.add(key)
            problems.append(text)

    for name, page in built.items():
        where = f"{SITE}/{name}"
        for asked in sorted(ASKS.keys() & page.classes):
            problem(asked, f"{where}: the page has {ASKS[asked]}.")
        for address, how in page.links:
            parts = urlsplit(address)
            if parts.scheme.lower() not in ("", "http", "https"):
                continue  # mailto:, data: and the like name no site
            path = unquote(parts.path)
            if parts.netloc:
                if not home.netloc or parts.netloc.lower() != home.netloc.lower():
                    if how:
                        problem(address, f"{where}: the page {how} {address}, which is on another site.")
                    continue
                path = path or "/"
            target = name
            if path.startswith("/"):
                if not path.startswith(root):
                    continue  # the same host, outside the site
                target = posixpath.normpath("/" + path[len(root):])
            elif path:
                target = posixpath.normpath(posixpath.join("/" + posixpath.dirname(name), path))
            if path:
                target = target.lstrip("/")
                if target in ("beta.json", "beta") or target.startswith("beta/"):
                    continue
                if (SITE / target).is_dir():
                    target = posixpath.join(target, "index.html")
                if not (SITE / target).is_file():
                    problem(target, f"{where}: {address} leads to no file of the site.")
                    continue
            heading = unquote(parts.fragment)
            if heading and target in built and heading not in built[target].ids:
                problems.append(f"{where}: {address} leads to no heading of that page.")

    for script in sorted(GUIDE.rglob("*.js")):
        for wanted in WANTED.findall(script.read_text(encoding="utf-8")):
            if not any(wanted in page.ids for page in built.values()):
                problems.append(f"{script}: the script asks for the id {wanted}, which no page has.")

    for file in sorted(SITE.rglob("*.css")):
        for address in SHEET.findall(file.read_text(encoding="utf-8")):
            host = urlsplit(address).netloc.lower()
            if not home.netloc or host != home.netloc.lower():
                problem(address, f"{file}: the style sheet loads {address}, which is on another site.")
    return problems


def main():
    problems = navigation() + site()
    for problem in problems:
        print(f"::error::{problem}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
