// SimHost.cpp - see SimHost.h.
#include <afxwin.h>
#include "SimHost.h"
#include "core/humans/PopulationGen.h"
#include "core/humans/Templates.h"
#include "core/persistence/SaveLoad.h"
#include <cwctype>
#include <fstream>
#include <sstream>

using namespace tge;

std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

void SimHost::wireSystems() {
    Tuning tune;
    ecology_ = std::make_unique<Ecology>(tune.foodRegrowDays);
    humanSys_ = std::make_unique<HumanSystem>(tune);
    wildfire_ = std::make_unique<Wildfire>(tune);
    sim_->addSystem(ecology_.get());     // environment first: food regrows, then people act
    sim_->addSystem(wildfire_.get());    // then fire spreads and burns out, then people act (and flee)
    sim_->addSystem(humanSys_.get());
    if (politics_) sim_->addSystem(&sim_->politics());   // civilization last: kings/wars/science
}

bool SimHost::init(const std::wstring& dataDir, uint64_t seed, int pop) {
    return initEx(dataDir, seed, pop, WORLD_W, WORLD_H, false);
}

bool SimHost::initEx(const std::wstring& dataDir, uint64_t seed, int pop, int w, int h, bool politics) {
    dataDir_ = dataDir;
    seed_ = seed;
    pop_ = pop;
    worldW_ = w; worldH_ = h; politics_ = politics;
    DynArray<Template> templates;
    std::string err;
    if (!loadTemplatesFile(narrow(dataDir + L"\\populations\\templates.json"), templates, err)) {
        lastError_ = "templates.json: " + err;
        return false;
    }
    sim_ = std::make_unique<Simulation>(seed, 0, w, h);
    wireSystems();
    if (PopulationGen::populateFamilies(*sim_, pop, templates, Tuning()) == 0) {
        lastError_ = "could not place the population";
        return false;
    }
    sim_->politics().enabled = politics;
    if (politics) sim_->politics().found(sim_->world(), sim_->humans(), sim_->history(), sim_->rngPolitics());
    family_.build(sim_->humans());
    names_.reset();
    names_.update(sim_->humans());
    feedRng_ = Rng(seed ^ 0xFEEDULL);
    feed.clear();
    eventsSeen_ = 0;
    collectFeed();
    return true;
}

void SimHost::step() {
    sim_->step();
    if (sim_->humans().size() != family_.size()) family_.build(sim_->humans());   // births
    names_.update(sim_->humans());
    collectFeed();
}

int SimHost::alive() const {
    int n = 0;
    for (size_t i = 0; i < sim_->humans().size(); ++i) if (sim_->humans()[i].alive) ++n;
    return n;
}

// Every new event that tells a story becomes one feed line (prehistory and day-0 arrivals do not).
void SimHost::collectFeed() {
    const History& h = sim_->history();
    for (; eventsSeen_ < h.size(); ++eventsSeen_) {
        const EventRecord& e = h.get((EventId)eventsSeen_);
        if (e.flags & EF_PREHISTORY) continue;
        int tone;
        switch (e.type) {
            case EventType::Theft: case EventType::Death: case EventType::Hoarding:
            case EventType::War: case EventType::Battle: case EventType::Conquest: tone = 2; break;
            case EventType::Trade: case EventType::Rescue: case EventType::Peace:
            case EventType::LeaderElected: case EventType::Discovered: case EventType::SettlementFounded: tone = 1; break;
            case EventType::Hunger: tone = 0; break;
            default: continue;                       // births at day 0 etc. are not news
        }
        FeedItem it;
        it.tick = e.tick;
        it.event = (EventId)eventsSeen_;
        it.actor = e.actors.size() > 0 ? e.actors[0] : -1;
        it.tone = tone;
        it.type = (int)e.type;
        std::wstring said = widen(narrator_.narrate(e, h, sim_->humans(), feedRng_));
        // Some narrator lines already start with "Day N: "; the feed adds the day itself.
        const std::wstring dayPrefix = L"Day " + std::to_wstring(e.tick) + L": ";
        if (said.compare(0, dayPrefix.size(), dayPrefix) == 0) said = said.substr(dayPrefix.size());
        if (!said.empty()) said[0] = (wchar_t)towupper(said[0]);
        it.text = L"Day " + std::to_wstring(e.tick) + L" · " + said;
        feed.push_back(std::move(it));
    }
}

bool SimHost::save(const std::wstring& path) const {
    // Open with the wide path: a UTF-8 std::string path breaks for folders with accents on Windows.
    std::ofstream out(path.c_str(), std::ios::binary);
    if (!out) return false;
    out << SaveLoad::toJson(*sim_);
    out.close();                                       // a full disk shows up here, not earlier
    return !out.fail();
}

bool SimHost::load(const std::wstring& path) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) { lastError_ = "cannot open the file"; return false; }
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string text = ss.str();
    // The constructor needs the seed: read it from the file first, then restore everything.
    const size_t k = text.find("\"seed\"");
    if (k == std::string::npos) { lastError_ = "not a save file"; return false; }
    const uint64_t seed = std::strtoull(text.c_str() + text.find(':', k) + 1, nullptr, 10);
    // Build the new world on the side; the running one is only replaced if the load succeeds.
    std::unique_ptr<Simulation> oldSim = std::move(sim_);
    std::unique_ptr<Ecology> oldEco = std::move(ecology_);
    std::unique_ptr<Wildfire> oldFire = std::move(wildfire_);
    std::unique_ptr<HumanSystem> oldHum = std::move(humanSys_);
    const bool oldPolitics = politics_;
    politics_ = true;                                  // wire the kingdoms; the save says if they are on
    sim_ = std::make_unique<Simulation>(seed, 0);
    wireSystems();
    if (!SaveLoad::fromJson(*sim_, text)) {
        sim_ = std::move(oldSim);
        ecology_ = std::move(oldEco);
        wildfire_ = std::move(oldFire);
        humanSys_ = std::move(oldHum);
        politics_ = oldPolitics;
        lastError_ = "the file is damaged or was not saved by this program";
        return false;
    }
    politics_ = sim_->politics().enabled;
    worldW_ = sim_->world().width();
    worldH_ = sim_->world().height();
    seed_ = seed;
    family_.build(sim_->humans());
    names_.reset();
    names_.update(sim_->humans());
    feedRng_ = Rng(seed ^ 0xFEEDULL);
    feed.clear();
    eventsSeen_ = 0;
    collectFeed();
    return true;
}

std::wstring SimHost::obituary(HumanId id) const {
    Rng r(seed_ ^ (uint64_t)(uint32_t)id);
    return widen(narrator_.obituary(id, sim_->history(), sim_->humans(), r));
}
