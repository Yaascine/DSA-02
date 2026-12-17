// PoliticsTest.cpp - the gated civilization layer: founding, kings, science, wars, determinism,
// save/load roundtrip, and the invariant that a DISABLED politics block leaves the legacy hash alone.
#include "doctest.h"
#include "core/sim/Simulation.h"
#include "core/persistence/SaveLoad.h"

using namespace tge;

namespace {
void makeEmpire(uint64_t seed, Simulation& s) {   // Simulation is non-copyable: configure in place
    (void)seed;
    s.politics().enabled = true;
    s.politics().found(s.world(), s.humans(), s.history(), s.rngPolitics());
    s.addSystem(&s.politics());                   // the engine must tick it, like SimHost does
}
int countType(const Simulation& s, EventType t) {
    int n = 0;
    for (size_t i = 0; i < s.history().size(); ++i) if (s.history().get((EventId)i).type == t) ++n;
    return n;
}
}

TEST_CASE("empire founding creates kingdoms with kings and territory") {
    Simulation s(55, 110, 96, 96);
    makeEmpire(55, s);
    CHECK(s.politics().factions.size() == 4);
    for (size_t f = 0; f < s.politics().factions.size(); ++f) {
        CHECK(s.politics().factions[f].king >= 0);
        CHECK(s.politics().territory((int)f) > 0);
    }
    CHECK(s.politics().regions.sets() > 0);
    CHECK(countType(s, EventType::SettlementFounded) == 4);
}

TEST_CASE("empire runs: science, wars and succession happen deterministically") {
    Simulation a(55, 110, 96, 96), b(55, 110, 96, 96);
    makeEmpire(55, a); makeEmpire(55, b);
    a.run(300); b.run(300);
    CHECK(a.stateHash() == b.stateHash());
    CHECK(countType(a, EventType::Discovered) >= 1);      // science advances
    CHECK(countType(a, EventType::War) >= 1);             // relations decay into war
    CHECK(countType(a, EventType::Battle) >= 1);
    CHECK(a.politics().techs() >= 1);
    for (size_t f = 0; f < a.politics().factions.size(); ++f)
        if (a.politics().factions[f].alive) CHECK(a.politics().factions[f].king >= 0);
}

TEST_CASE("disabled politics leaves the legacy world hash untouched") {
    Simulation a(55, 80), b(55, 80);
    a.run(180); b.run(180);
    CHECK(a.stateHash() == b.stateHash());
    CHECK_FALSE(a.politics().enabled);
    // enabling the layer on the same seed must change the hash (it is real state)
    Simulation c(55, 110, 96, 96);
    makeEmpire(55, c);
    c.run(180);
    CHECK(c.stateHash() != a.stateHash());
}

TEST_CASE("empire save/load roundtrip preserves the civilization hash") {
    Simulation a(55, 110, 96, 96);
    makeEmpire(55, a);
    a.run(200);
    const std::string text = SaveLoad::toJson(a);
    Simulation b(55, 0, 96, 96);
    REQUIRE(SaveLoad::fromJson(b, text));
    b.addSystem(&b.politics());   // SimHost wires systems on load; the core test must mirror that
    CHECK(b.politics().enabled);
    CHECK(b.politics().factions.size() == a.politics().factions.size());
    CHECK(b.stateHash() == a.stateHash());
    b.run(50);
    Simulation c(55, 110, 96, 96);
    makeEmpire(55, c);
    c.run(250);
    CHECK(b.stateHash() == c.stateHash());   // loaded game continues identically
}

TEST_CASE("peace lasts: the same two kingdoms do not go back to war the next day") {
    Simulation s(55, 200, 96, 96);
    makeEmpire(55, s);
    s.run(365);
    const auto& wars = s.politics().wars;
    REQUIRE(countType(s, EventType::Peace) >= 1);         // otherwise this test shows nothing
    for (size_t i = 0; i < wars.size(); ++i)
        for (size_t k = i + 1; k < wars.size(); ++k)
            if (wars[i].a == wars[k].a && wars[i].b == wars[k].b) CHECK(wars[k].start - wars[i].start > 10);
}
