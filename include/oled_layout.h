#pragma once
#include "display_ui.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace OledLayout {
constexpr unsigned width = 128, height = 64, rows = height / 8, cols = width / 6;
using Frame = std::array<uint8_t, width * rows>;
using Screen = std::array<std::array<char, cols>, rows>;

class PageCycle {
    const uint32_t intervalMs_;
    uint32_t last_ = 0;
    bool running_ = false;
public:
    explicit PageCycle(uint32_t intervalMs = 8000) : intervalMs_(intervalMs) {}
    void reset(uint32_t now) { last_ = now; }
    bool advance(uint32_t now, bool fresh) {
        if (fresh && !running_) reset(now);
        running_ = fresh;
        if (!running_ || !intervalMs_ || uint32_t(now - last_) < intervalMs_) return false;
        reset(now);
        return true;
    }
};

inline void text(Screen& screen, unsigned row, unsigned column, const char* value, unsigned limit) {
    const auto size = std::min({std::size_t(limit), std::size_t(cols - column), std::strlen(value)});
    std::copy_n(value, size, screen[row].begin() + column);
}

inline void reading(char (&out)[32], const DisplayUi::Cell& cell, bool fresh, unsigned space) {
    std::memcpy(out, "--", 3);
    if (!fresh || !cell.value.valid || !std::isfinite(cell.value.number)) return;
    const char* unit = std::strcmp(cell.field->unit, "mg/ciclo") == 0 ? "mg/c" : cell.field->unit;
    for (int decimals = int(cell.field->decimals); decimals >= 0; --decimals) {
        const int size = std::snprintf(out, sizeof(out), "%.*f%s%s", decimals,
                                      cell.value.number, *unit && *unit != '%' ? " " : "", unit);
        if (size > 0 && unsigned(size) <= space) return;
    }
    std::memcpy(out, "--", 3);
}

inline const char* label(const DisplayConfig::Field& field) {
    if (!std::strcmp(field.key, "radiator_candidate_c")) return "Uscita rad";
    if (!std::strcmp(field.key, "oil_candidate_c")) return "Olio";
    if (!std::strcmp(field.key, "gear")) return "Marcia";
    if (!std::strcmp(field.key, "maf_g_s")) return "MAF";
    if (!std::strcmp(field.key, "idle_actuator_pct")) return "Attuat. min.";
    return field.label;
}

inline Screen compose(const DisplayUi::PageView& view, bool seenData) {
    Screen screen;
    for (auto& row : screen) row.fill(' ');
    if (!view.page) return screen;
    char counter[16];
    std::snprintf(counter, sizeof(counter), "%u/%u", unsigned(view.index + 1), unsigned(view.count));
    const unsigned right = cols - unsigned(std::strlen(counter));
    const char* title = view.page->title;
    if (!std::strcmp(title, "Correzioni carburazione")) title = "Carburazione";
    if (!std::strcmp(title, "Tensione e aspirazione")) title = "Alimentazione";
    text(screen, 0, 0, title, right - 1);
    text(screen, 0, right, counter, cols);
    // A six-value list uses the separator row and keeps the last row for status.
    constexpr unsigned maxListRows = rows - 2;
    const bool grid = view.page->count > maxListRows || !std::strcmp(view.page->layout, "grid");
    const unsigned firstRow = !grid && view.page->count == maxListRows ? 1 : 2;
    if (firstRow == 2) screen[1].fill('-');
    const bool compact = grid && view.page->count > 4;
    for (unsigned i = 0; i < view.page->count; ++i) {
        const auto& cell = view.cells[i];
        if (!cell.field) continue;
        char value[32];
        const char* name = label(*cell.field);
        if (grid) {
            constexpr unsigned half = cols / 2;
            const unsigned column = (i % 2) * (half + 1);
            const unsigned row = 2 + (i / 2) * (compact ? 1 : 2);
            const unsigned room = compact ? 6 : half;
            reading(value, cell, view.fresh, room);
            text(screen, row, column, name, compact ? half - room : half);
            text(screen, row + !compact, column + half - unsigned(std::strlen(value)), value, room);
        } else {
            reading(value, cell, view.fresh, 10);
            const unsigned column = cols - unsigned(std::strlen(value));
            text(screen, i + firstRow, 0, name, column - 1);
            text(screen, i + firstRow, column, value, cols);
        }
    }
    const bool candidate = std::any_of(view.cells.begin(), view.cells.end(), [](const auto& cell) {
        return cell.field && (!std::strcmp(cell.field->key, "oil_candidate_c") ||
                              !std::strcmp(cell.field->key, "radiator_candidate_c"));
    });
    const char* status = seenData ? "DATI SCADUTI" : "ATTESA DATI ECU";
    if (view.fresh) status = candidate ? "TEMP. NON VALIDATE" : "DATI LIVE";
    text(screen, rows - 1, 0, status, cols);
    return screen;
}

inline const uint8_t* glyph(char letter) {
    static constexpr uint8_t numbers[][5] = {
        {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x62,0x51,0x49,0x49,0x46},
        {0x22,0x41,0x49,0x49,0x36},{0x18,0x14,0x12,0x7f,0x10},{0x2f,0x49,0x49,0x49,0x31},
        {0x3e,0x49,0x49,0x49,0x32},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{0x26,0x49,0x49,0x49,0x3e}
    };
    static constexpr uint8_t letters[][5] = {
        {0x7e,9,9,9,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},
        {0x7f,0x41,0x41,0x41,0x3e},{0x7f,0x49,0x49,0x49,0x41},{0x7f,9,9,9,1},
        {0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0,0x41,0x7f,0x41,0},
        {0x20,0x40,0x41,0x3f,1},{0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},
        {0x7f,2,0x0c,2,0x7f},{0x7f,2,4,8,0x7f},{0x3e,0x41,0x41,0x41,0x3e},
        {0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},
        {0x26,0x49,0x49,0x49,0x32},{1,1,0x7f,1,1},{0x3f,0x40,0x40,0x40,0x3f},
        {0x0f,0x30,0x40,0x30,0x0f},{0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,8,0x14,0x63},
        {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43}
    };
    if (letter >= 'a' && letter <= 'z') letter -= 'a' - 'A';
    if (letter >= 'A' && letter <= 'Z') return letters[letter - 'A'];
    if (letter >= '0' && letter <= '9') return numbers[letter - '0'];
    static constexpr char symbols[] = " .-/%*?";
    static constexpr uint8_t marks[][5] = {
        {0,0,0,0,0},{0,0,0x60,0x60,0},{8,8,8,8,8},{0x60,0x18,4,2,1},
        {0x23,0x13,8,0x64,0x62},{0x14,8,0x3e,8,0x14},{2,1,0x51,9,6}
    };
    const auto mark = std::strchr(symbols, letter);
    if (!letter) return marks[0];
    return marks[mark ? mark - symbols : std::size(marks) - 1];
}

inline Frame rasterize(const Screen& screen) {
    Frame frame{};
    for (unsigned row = 0; row < rows; ++row)
        for (unsigned column = 0; column < cols; ++column)
            std::copy_n(glyph(screen[row][column]), 5, frame.begin() + row * width + 1 + column * 6);
    return frame;
}
} // namespace OledLayout
