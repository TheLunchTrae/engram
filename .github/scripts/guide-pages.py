#!/usr/bin/env python3
"""Checks what `zensical build --strict` leaves unchecked in the user guide.

    guide-pages.py

Run it in the repository root after the build. Zensical checks a link only
when it is the relative path of a Markdown file or an image, and does not
check the navigation. This script reads the built site, so it sees every link
however the page wrote it, the navigation's links included. It fails, and
names each problem, when:

- `nav` in docs/zensical.toml and the pages in docs/user/ are not the same
  set, so that the navigation leads to every page;
- a link or a file that a page of the site loads points inside the site at a
  file or a heading that is not there;
- a page loads a file from another site, or has what makes the theme ask
  another site: a Mermaid diagram, or the repository's box that `repo_url`
  adds.
"""

import pathlib
import posixpath
import sys
import tomllib
from html.parser import HTMLParser
from urllib.parse import unquote, urlsplit

CONFIG = pathlib.Path("docs/zensical.toml")
GUIDE = pathlib.Path("docs/user")
SITE = pathlib.Path("docs/site")

# What a browser fetches by itself: these tags' `src`, and a `link` whose
# `rel` is one of LOADING. An `a` is only followed when the reader selects it.
LOADS = {"script", "img", "iframe", "source", "video", "audio", "embed", "track"}
LOADING = {"stylesheet", "icon", "preload", "modulepreload", "prefetch", "preconnect", "dns-prefetch", "manifest"}
# A class that makes the theme's script ask another site.
ASKS = {
    "mermaid": "a Mermaid diagram, which the theme draws with a script from another site",
    "md-source": "the repository's box, for which the theme asks GitHub on every visit: remove repo_url",
}


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()
        self.classes = set()
        self.links = []  # (address, whether the browser fetches it by itself)

    def handle_starttag(self, tag, attrs):
        attrs = {name: value or "" for name, value in attrs}
        for name in ("id", "name"):
            if attrs.get(name):
                self.ids.add(attrs[name])
        self.classes.update(attrs.get("class", "").split())
        if tag == "a" and "href" in attrs:
            self.links.append((attrs["href"], False))
        elif tag == "link" and "href" in attrs:
            self.links.append((attrs["href"], bool(LOADING & set(attrs.get("rel", "").lower().split()))))
        elif tag in LOADS and "src" in attrs:
            self.links.append((attrs["src"], True))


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

    problems = []
    # What the navigation or the theme does wrong, it does on every page: one
    # line names it.
    missing = set()
    asking = set()
    for name, page in built.items():
        where = f"{SITE}/{name}"
        for asked in sorted(ASKS.keys() & page.classes - asking):
            asking.add(asked)
            problems.append(f"{where}: the page has {ASKS[asked]}.")
        for address, fetched in page.links:
            parts = urlsplit(address)
            if parts.scheme or parts.netloc:
                if fetched and parts.scheme not in ("data", "blob"):
                    problems.append(f"{where}: the page loads {address} from another site.")
                continue
            target = name
            if parts.path:
                target = posixpath.normpath(posixpath.join("/" + posixpath.dirname(name), unquote(parts.path)))
                target = target.lstrip("/")
                if (SITE / target).is_dir():
                    target = posixpath.join(target, "index.html")
                if not (SITE / target).is_file():
                    if target not in missing:
                        missing.add(target)
                        problems.append(f"{where}: {address} leads to no file of the site.")
                    continue
            heading = unquote(parts.fragment)
            if heading and target in built and heading not in built[target].ids:
                problems.append(f"{where}: {address} leads to no heading of that page.")
    return problems


def main():
    problems = navigation() + site()
    for problem in problems:
        print(f"::error::{problem}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
