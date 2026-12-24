#!/usr/bin/env bash
# Makes one package for each mod in mods/ out of the packages that the build
# for each platform made.
#
#   merge-packages.sh <directory of the builds> <directory for the packages>
#
# The directory of the builds holds geode-build-win, geode-build-macm1 and
# geode-build-macintel, and each of them <mod ID>.geode for every mod. A
# merged package holds <mod ID>.dll for Windows and <mod ID>.dylib for macOS,
# and Geode loads the one named for the platform it runs on. The .dylib holds
# the code for Apple Silicon and for Intel.
#
# A package holds nothing else that depends on the platform, and the script
# refuses builds that differ in anything else, mod.json included: what a
# package says of itself is then the same on every platform.
set -euo pipefail

builds=$1
mkdir -p "$2"
merged=$(cd "$2" && pwd)

lipo=$(command -v llvm-lipo || { compgen -c llvm-lipo- || true; } | sort -V | tail -n 1)
if [ -z "$lipo" ]; then
    echo "::error::llvm-lipo is not installed. It joins the two Mac binaries of a mod."
    exit 1
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for manifest in mods/*/mod.json; do
    id=$(jq -r .id "$manifest")
    for target in win macm1 macintel; do
        binary=$id.dylib
        if [ "$target" = win ]; then
            binary=$id.dll
        fi
        package="$builds/geode-build-$target/$id.geode"
        if [ ! -f "$package" ]; then
            echo "::error::The build for $target has no package named $id.geode."
            exit 1
        fi
        mkdir -p "$work/$id/$target" "$work/$id/binary/$target"
        unzip -q "$package" -d "$work/$id/$target"
        if [ ! -f "$work/$id/$target/$binary" ]; then
            echo "::error::The package of $id for $target has no $binary."
            exit 1
        fi
        mv "$work/$id/$target/$binary" "$work/$id/binary/$target/"
    done
    for target in macm1 macintel; do
        if ! diff -r "$work/$id/win" "$work/$id/$target"; then
            echo "::error::The packages of $id for win and $target differ in more than the binary."
            exit 1
        fi
    done

    # Joining fails when both binaries are for one architecture.
    "$lipo" -create "$work/$id/binary/macm1/$id.dylib" "$work/$id/binary/macintel/$id.dylib" \
        -output "$work/$id/$id.dylib"
    "$lipo" "$work/$id/$id.dylib" -verify_arch arm64 x86_64
    # The package records the binary's time. With the time of a build's binary,
    # the same builds make the same package, byte for byte.
    touch -r "$work/$id/binary/macm1/$id.dylib" "$work/$id/$id.dylib"

    # The Windows package with the Mac binary added. zip compresses the way
    # the package is compressed already, which every reader of a package in
    # this repository reads.
    cp "$builds/geode-build-win/$id.geode" "$merged/$id.geode"
    (cd "$work/$id" && zip -q -X "$merged/$id.geode" "$id.dylib")
    unzip -Z1 "$merged/$id.geode" | sort | tr '\n' ' '
    echo
done
