#include "installer/catalog.hpp"

namespace installer {

namespace {

constexpr ManagedMod kCatalog[] = {
    {"engram", "thelunchtrae.engram", "Engram", true},
    {"installer", "thelunchtrae.engram-installer", "Engram Installer", true},
};

} // namespace

std::span<const ManagedMod> catalog() {
    return kCatalog;
}

} // namespace installer
