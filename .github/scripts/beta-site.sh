#!/usr/bin/env bash
# Writes the beta site into a directory: the packages of one build under a
# path of their own, and the list that names them.
#
#   beta-site.sh <directory of the packages> <commit> <site directory>
#
# The site has beta.json and beta/<commit>/<mod ID>.geode. Every address of a
# package holds the commit, so a list and the packages of another build never
# go together: the installer takes the commit from the list it read.
#
# What the list says of a package is read from the package's own mod.json,
# which is what Geode goes by. docs/developer/installer.md describes the list.
set -euo pipefail
shopt -s nullglob

packages=$1
commit=$2
site=$3

if ! [[ $commit =~ ^[0-9a-f]{40}$ ]]; then
    echo "::error::\"$commit\" is not a commit."
    exit 1
fi

ids=$(jq -s 'map(.id)' mods/*/mod.json)
mkdir -p "$site/beta/$commit"

mods='[]'
for id in $(jq -r '.[]' <<<"$ids"); do
    package="$packages/$id.geode"
    if [ ! -f "$package" ]; then
        echo "::error::The build has no package named $id.geode."
        exit 1
    fi
    own=$(unzip -p "$package" mod.json)
    if [ "$(jq -r .id <<<"$own")" != "$id" ]; then
        echo "::error::$id.geode holds the mod $(jq -r .id <<<"$own")."
        exit 1
    fi
    # Between the mods here a requirement is the short form, a string.
    entry=$(jq -n \
        --argjson own "$own" \
        --argjson ids "$ids" \
        --arg sha256 "$(sha256sum "$package" | cut -d ' ' -f 1)" \
        --argjson size "$(stat -c %s "$package")" \
        '{
            id: $own.id,
            version: $own.version,
            size: $size,
            sha256: $sha256,
            requires: (($own.dependencies // {}) | with_entries(select(.key as $id | $ids | index($id))))
        }')
    if ! jq -e '.requires | all(type == "string")' <<<"$entry" > /dev/null; then
        echo "::error::$id requires another mod of mods/ in a form other than \"<ID>\": \"<requirement>\"."
        exit 1
    fi
    mods=$(jq --argjson entry "$entry" '. + [$entry]' <<<"$mods")
    cp "$package" "$site/beta/$commit/$id.geode"
done

jq -n --arg commit "$commit" --argjson mods "$mods" '{commit: $commit, mods: $mods}' > "$site/beta.json"

# The page a person sees at the site's address.
cat > "$site/index.html" <<'PAGE'
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Engram betas</title>
<p>This site holds the latest beta builds of the Engram mods for Geometry Dash.
The Engram Installer installs them when its <b>Install betas</b> setting is on.
See <a href="https://github.com/TheLunchTrae/engram">the repository</a>.</p>
</html>
PAGE

jq . "$site/beta.json"
