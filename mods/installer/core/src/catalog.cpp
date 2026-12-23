#include "installer/catalog.hpp"

namespace installer {

namespace {

constexpr ManagedMod kCatalog[] = {
    {"engram", "thelunchtrae.engram", "Engram", true},
    {"installer", "thelunchtrae.engram-installer", "Engram Installer", true},
    {"lab", "thelunchtrae.engram-lab", "Engram Lab", false},
};

} // namespace

std::span<const ManagedMod> catalog() {
    return kCatalog;
}

} // namespace installer
