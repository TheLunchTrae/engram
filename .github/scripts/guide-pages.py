#!/usr/bin/env python3
"""Checks what `zensical build --strict` leaves unchecked in the user guide.

    guide-pages.py

Run it in the repository root. Zensical checks a link only when it is the
relative path of a file, and does not check the navigation at all. This script
fails, and names each problem, when:

- `nav` in docs/zensical.toml and the pages in docs/user/ are not the same
  set, so that the navigation leads to every page and to no page that is not
  there;
- a link in a page is one that Zensical does not check: a path from the site's
  root, or the address of a built page instead of the path of its file;
- a page has a Mermaid diagram, which the theme draws with a script that it
  loads from another site.
"""

import pathlib
import re
import sys
import tomllib

CONFIG = pathlib.Path("docs/zensical.toml")
GUIDE = pathlib.Path("docs/user")

LINK = re.compile(r"\]\(\s*<?([^)\s>]+)")
FENCE = re.compile(r"^\s*(```|~~~)\s*(\w*)")
ELSEWHERE = re.compile(r"^[a-z][a-z0-9+.-]*:")


def nav_pages(entry):
    if isinstance(entry, str):
        yield entry
    elif isinstance(entry, list):
        for item in entry:
            yield from nav_pages(item)
    elif isinstance(entry, dict):
        for value in entry.values():
            yield from nav_pages(value)


def unchecked(target):
    """Whether a link's target is one that Zensical does not check."""
    if ELSEWHERE.match(target) or target.startswith("#"):
        return False
    path = target.split("#", 1)[0]
    return path.startswith("/") or "." not in path.rsplit("/", 1)[-1]


def main():
    problems = []

    nav = list(nav_pages(tomllib.loads(CONFIG.read_text(encoding="utf-8"))["project"]["nav"]))
    pages = {page.relative_to(GUIDE).as_posix() for page in GUIDE.rglob("*.md")}
    for page in sorted(set(nav) - pages):
        problems.append(f"{CONFIG}: nav names {page}, which is not in {GUIDE}/.")
    for page in sorted(pages - set(nav)):
        problems.append(f"{GUIDE}/{page}: the page is not in nav in {CONFIG}.")
    for page in sorted({page for page in nav if nav.count(page) > 1}):
        problems.append(f"{CONFIG}: nav names {page} more than once.")

    for page in sorted(pages):
        fenced = False
        for number, line in enumerate((GUIDE / page).read_text(encoding="utf-8").splitlines(), 1):
            where = f"{GUIDE}/{page}:{number}"
            if fence := FENCE.match(line):
                if not fenced and fence.group(2) == "mermaid":
                    problems.append(f"{where}: a Mermaid diagram loads a script from another site.")
                fenced = not fenced
                continue
            if fenced:
                continue
            for target in LINK.findall(line):
                if unchecked(target):
                    problems.append(f"{where}: link to another page by the relative path of its file, not {target}.")

    for problem in problems:
        print(f"::error::{problem}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
