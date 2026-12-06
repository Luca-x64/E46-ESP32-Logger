#include "ssd1309.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); std::exit(1); } } while (0)

struct Send {
    struct Write { uint8_t address, control; std::vector<uint8_t> data; };
    std::vector<Write> writes;
    bool connected = false;

    bool operator()(uint8_t address, uint8_t control, const uint8_t* data, std::size_t size) {
        writes.push_back({address, control, size ? std::vector<uint8_t>(data, data + size)
                                                : std::vector<uint8_t>()});
        return address == 0x3d && connected;
    }
};

int main() {
    DisplayUi::Model model;
    const auto waiting = OledLayout::compose(model.view(), false);
    const auto line = [](const OledLayout::Screen& screen, unsigned row) {
        return std::string(screen[row].begin(), screen[row].end());
    };
    CHECK(line(waiting, 0) == "Temperature       1/4");
    CHECK(line(waiting, 7).find("ATTESA DATI ECU") == 0);
    CHECK(line(waiting, 2).find("--") != std::string::npos);

    Ms42::AnalogSnapshot sample{};
    sample.oilCandidateC = 92;
    sample.coolantC = 85.5;
    sample.radiatorCandidateC = 61;
    sample.stftPercent[0] = -5.25;
    model.update(sample, true, 1, 1200, 1);
    const auto temps = OledLayout::compose(model.view(), true);
    CHECK(line(temps, 2).find("92.0 C") != std::string::npos);
    CHECK(line(temps, 3).find("85.50 C") != std::string::npos);
    CHECK(line(temps, 4).find("Uscita rad.*") == 0);
    CHECK(line(temps, 7).find("* NON VALIDATO") == 0);
    CHECK(line(OledLayout::compose(model.view(), true, true), 7).find("DEMO * NON VALIDATO") == 0);
    model.next();
    CHECK(line(OledLayout::compose(model.view(), true), 3).find("Marcia stim.") == 0);
    model.next();
    const auto trim = OledLayout::compose(model.view(), true);
    CHECK(line(OledLayout::compose(model.view(), true, true), 7).find("DEMO DATI SIMULATI") == 0);
    CHECK(line(trim, 2).find("STFT B1") == 0 && line(trim, 2).find("LTFT B1") != std::string::npos);
    CHECK(line(trim, 3).find("-5.25%") != std::string::npos && line(trim, 3).find("--") != std::string::npos);
    model.update(sample, false, 1, 1200, 1);
    const auto stale = OledLayout::compose(model.view(), true);
    CHECK(line(stale, 7).find("DATI SCADUTI") == 0);
    CHECK(line(stale, 3).find("-5.25%") == std::string::npos);

    OledLayout::PageCycle cycle;
    constexpr uint32_t start = UINT32_MAX - 20;
    CHECK(!cycle.advance(start, true) && !cycle.advance(start + 7999u, true));
    CHECK(cycle.advance(start + 8000u, true) && !cycle.advance(start + 9000u, false));
    CHECK(!cycle.advance(start + 60000u, true));
    cycle.reset(start + 67000u);
    CHECK(!cycle.advance(start + 74999u, true) && cycle.advance(start + 75000u, true));

    OledLayout::PageCycle manualCycle(0);
    CHECK(!manualCycle.advance(0, true) && !manualCycle.advance(UINT32_MAX, true));

    OledLayout::PageCycle demoCycle(4000);
    CHECK(!demoCycle.advance(10, true));
    CHECK(!demoCycle.advance(4009, true) && demoCycle.advance(4010, true));
    CHECK(!demoCycle.advance(8009, true) && demoCycle.advance(8010, true));

    Ssd1309::Panel panel;
    Send bus;
    auto frame = OledLayout::rasterize(waiting);
    const auto tick = [&](uint32_t time) { return panel.poll(time, frame, std::ref(bus)); };
    using Event = Ssd1309::Event;
    using State = Ssd1309::State;
    CHECK(panel.state() == State::Probing);
    CHECK(tick(99) == Event::None && bus.writes.empty());
    CHECK(tick(100) == Event::Unavailable && bus.writes.size() == 2);
    CHECK(panel.state() == State::NoResponse);
    CHECK(tick(3099) == Event::None && bus.writes.size() == 2);
    bus.connected = true;
    CHECK(tick(3100) == Event::None && panel.address() == 0x3d);
    CHECK(panel.state() == State::Initializing);
    const auto& setup = bus.writes.back().data;
    CHECK(setup.size() >= 3 && setup[0] == 0xfd && setup[1] == 0x12 && setup[2] == 0xae);
    bus.writes.clear();
    for (unsigned i = 0; i < 32; ++i) {
        CHECK(tick(3101 + i) == Event::None);
        const auto& command = bus.writes[2 * i];
        CHECK(command.control == 0 && command.data == std::vector<uint8_t>(
            {uint8_t(0xb0 | (i / 4)), 0, uint8_t(0x10 + (i % 4) * 2)}));
        const auto& data = bus.writes[2 * i + 1];
        CHECK(data.control == 0x40 && data.data == std::vector<uint8_t>(
            frame.begin() + i * 32, frame.begin() + (i + 1) * 32));
    }
    CHECK(tick(3133) == Event::Ready && bus.writes.back().data == std::vector<uint8_t>({0xaf}));
    CHECK(panel.state() == State::Ready);
    const auto writes = bus.writes.size();
    CHECK(tick(3134) == Event::None && bus.writes.size() == writes);
    frame[300] ^= 1;
    CHECK(tick(3135) == Event::None && bus.writes.size() == writes + 2);
    bus.connected = false;
    frame[301] ^= 1;
    CHECK(tick(3136) == Event::Unavailable && !panel.address());
    CHECK(panel.state() == State::TransferFailed);
    bus.connected = true;
    CHECK(tick(6136) == Event::None && panel.address() == 0x3d);
    for (unsigned i = 0; i < 32; ++i) CHECK(tick(6137 + i) == Event::None);
    CHECK(tick(6169) == Event::Ready);
    CHECK(panel.startTest(6170, std::ref(bus)));
    CHECK(panel.state() == State::Testing && bus.writes.back().data == std::vector<uint8_t>({0xa5, 0xaf}));
    CHECK(!panel.startTest(6171, std::ref(bus)));
    const auto writesDuringTest = bus.writes.size();
    CHECK(tick(7669) == Event::None && bus.writes.size() == writesDuringTest);
    CHECK(tick(7670) == Event::None && panel.state() == State::Ready);
    CHECK(bus.writes.back().data == std::vector<uint8_t>({0xa4}));
    bus.connected = false;
    CHECK(tick(10669) == Event::None);
    CHECK(tick(10670) == Event::Unavailable && !panel.address());

    Ssd1309::Panel fixed(0x3d);
    bus.writes.clear();
    CHECK(fixed.poll(100, frame, std::ref(bus)) == Event::Unavailable);
    CHECK(bus.writes.size() == 1 && bus.writes.front().address == 0x3d);
    std::puts("PASS SSD1309 layout, rotation and I2C recovery");
}
