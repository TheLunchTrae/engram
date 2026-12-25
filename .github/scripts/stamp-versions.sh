#!/usr/bin/env bash
# Stamps every mod in mods/ with this build's version. Only the working tree
# changes: nothing is committed.
#
#   stamp-versions.sh beta     for the betas of main
#   stamp-versions.sh alpha    for a test build
#
# The version is <base>-<stage>.<number>. The number is the count of commits
# up to this one, so a later commit of main has a higher one. The base is the
# version in mod.json, or the patch after it once that version has a release.
# A beta therefore sorts above every release and every earlier beta, and
# below the next release.
#
# A branch counts more commits than main has once the branch is merged as one
# commit. A test build is an alpha, so that it sorts below the betas of main
# whatever its number is.
#
# Geode takes a version with a suffix as older than the same numbers without
# one, and its build accepts such a version of a mod only for a requirement
# that names one too. So each requirement on another mod of mods/ becomes
# ">=" that mod's own stamped version: the mods of one build require each
# other.
set -euo pipefail
shopt -s nullglob

stage=${1-}
if [ "$stage" != beta ] && [ "$stage" != alpha ]; then
    echo "::error::A build is stamped as a beta or an alpha, not as \"$stage\"."
    exit 1
fi

number=$(git rev-list --count HEAD)
released=$(git ls-remote --tags origin | sed 's|.*refs/tags/||; s|\^{}$||')

stamps='{}'
for manifest in mods/*/mod.json; do
    slug=$(basename "$(dirname "$manifest")")
    version=$(jq -r .version "$manifest")
    if ! [[ $version =~ ^v([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then
        echo "::error file=$manifest::The version in $manifest is \"$version\". It has to be one such as v1.2.3."
        exit 1
    fi
    base=$version
    if grep -qxF "$slug-$version" <<<"$released"; then
        base="v${BASH_REMATCH[1]}.${BASH_REMATCH[2]}.$((BASH_REMATCH[3] + 1))"
    fi
    stamps=$(jq --arg id "$(jq -r .id "$manifest")" --arg stamp "$base-$stage.$number" '.[$id] = $stamp' <<<"$stamps")
done

for manifest in mods/*/mod.json; do
    # Only the short form is rewritten: the long form can make a dependency
    # optional, and a requirement written as a string makes it required.
    long=$(jq -r --argjson stamps "$stamps" '
        (.dependencies // {}) | to_entries[] | select($stamps[.key] and (.value | type) != "string") | .key
    ' "$manifest")
    if [ -n "$long" ]; then
        echo "::error file=$manifest::The requirement on $long in $manifest has to be a string such as \">=v1.2.3\"."
        exit 1
    fi
    jq --tab --argjson stamps "$stamps" '
        .version = $stamps[.id]
        | if has("dependencies") then
            .dependencies |= with_entries(if $stamps[.key] then .value = ">=" + $stamps[.key] else . end)
          else . end
    ' "$manifest" > "$manifest.stamped"
    mv "$manifest.stamped" "$manifest"
    echo "$(jq -r .id "$manifest") $(jq -r .version "$manifest")"
done
