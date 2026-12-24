#!/usr/bin/env bash
# Adds the beta set to the site's directory: the packages of one build under
# a path of their own, and the list that names them.
#
#   beta-site.sh <directory of the packages> <commit> <site directory>
#
# The script adds beta.json and beta/<commit>/<mod ID>.geode. Every address of
# a package holds the commit, so a list and the packages of another build
# never go together: the installer takes the commit from the list it read.
#
# The site directory may hold the user guide already. A directory that has
# beta.json or beta/ is refused, so nothing but this script supplies a list or
# a package.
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

if [ -e "$site/beta.json" ] || [ -e "$site/beta" ]; then
    echo "::error::$site has beta.json or beta/ already. Only the beta set may hold those names."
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

jq . "$site/beta.json"
