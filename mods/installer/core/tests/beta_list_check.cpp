// Reads a beta list the way the installer does, and checks that it is a
// whole set. The Build workflow runs it on the list it is about to publish,
// so a list that its script writes and the installer cannot use never
// reaches the beta site.
//
//   installer_beta_list_check <beta.json>

#include "installer/catalog.hpp"
#include "installer/packages.hpp"
#include "installer/plan.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace installer;

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: installer_beta_list_check <beta.json>\n";
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) {
        std::cerr << argv[1] << " cannot be read.\n";
        return 1;
    }
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    const auto mods = catalog();
    const auto betas = parseBetas(text, mods);
    if (!betas) {
        std::cerr << "The installer cannot use this list.\n";
        return 1;
    }
    if (betas->size() != mods.size()) {
        std::cerr << "The list has " << betas->size() << " of the " << mods.size() << " mods.\n";
        return 1;
    }
    // Installed on a game that has none of the mods, the set has to meet
    // every requirement between them by itself.
    const std::vector<std::optional<Installed>> nothing(mods.size());
    const Planned planned = planSet(mods, nothing, *betas, *betas);
    if (!planned.ok()) {
        std::cerr << planned.problem << "\n";
        return 1;
    }
    for (const Package& package : *betas) {
        std::cout << mods[package.mod].id << " " << package.version.toString() << "\n";
    }
    return 0;
}
