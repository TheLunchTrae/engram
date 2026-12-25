#include "engram/noclip.hpp"

#include <doctest/doctest.h>

using namespace engram;

namespace {

int objects[2];
const void* const spike = &objects[0];
const void* const block = &objects[1];

} // namespace

TEST_CASE("the first object that hits the player and does not kill is forgiven for the attempt, any other is noclip") {
    HitWatch hits;
    CHECK_FALSE(hits.survived(spike, false));
    CHECK_FALSE(hits.survived(spike, false));
    CHECK(hits.survived(block, false));

    // The next attempt starts over.
    hits.reset();
    CHECK_FALSE(hits.survived(block, false));
    CHECK(hits.survived(spike, false));
}

TEST_CASE("a hit known to be harmless is never noclip, and takes the first one's place") {
    HitWatch hits;
    CHECK_FALSE(hits.survived(spike, true));
    CHECK(hits.survived(block, false));
    CHECK_FALSE(hits.survived(block, true));
}

TEST_CASE("a hit by no object at all is one like another") {
    HitWatch hits;
    CHECK_FALSE(hits.survived(nullptr, false));
    CHECK(hits.survived(spike, false));
}
