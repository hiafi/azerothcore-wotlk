// Host test (RF-1B n1): the Sunken Temple drill's claim windows and Gale timing (mod-boss-mechanics MechanicDrill.h,
// program `sunken-temple-shapes`, read as text) against the live bosses' constants, so the R-1 BOT M3 drift (a drill
// window that no longer matches the boss) cannot come back silently. Built by tests/run.sh when BM's source is on hand
// (BM_SRC); the drill file's path comes in as SUNK_BM_DRILL_H.
#include "../src/SunkenTemple/AvatarOfHakkarLogic.h"
#include "../src/SunkenTemple/DreamscytheLogic.h"
#include "../src/SunkenTemple/MorphazHazzasLogic.h"
#include "../src/SunkenTemple/ShadeOfEranikusLogic.h"
#include "../src/SunkenTemple/WakeTheDreamerLogic.h"
#include "../src/SunkenTemple/WeaverLogic.h"
#include "check.h"
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef SUNK_BM_DRILL_H
#error "SUNK_BM_DRILL_H: the path of mod-boss-mechanics src/MechanicDrill.h (tests/run.sh sets it)"
#endif

namespace
{
    // One drill step: its line (the adjacent string literals joined).
    struct Step
    {
        std::string line;
    };

    // The steps of `program` in the drill file: from its `{ "<program>",` entry to the next program's entry.
    std::vector<Step> ProgramSteps(std::string const& text, std::string const& program)
    {
        std::vector<Step> steps;
        std::size_t const begin = text.find("{ \"" + program + "\",");
        if (begin == std::string::npos)
            return steps;
        std::size_t const end = text.find("\n            { \"", begin + 1);
        std::istringstream in(text.substr(begin, end == std::string::npos ? std::string::npos : end - begin));
        std::string row;
        bool open = false;
        while (std::getline(in, row))
        {
            std::size_t const brace = row.find_first_not_of(' ');
            bool const starts = brace != std::string::npos && row[brace] == '{' && row.find(", \"") != std::string::npos
                && row.find_first_of("0123456789", brace) == brace + 2;
            if (starts)
            {
                steps.push_back({});
                open = true;
            }
            if (!open)
                continue;
            // the row's string literals (drill lines hold no escaped quotes)
            std::size_t at = 0;
            std::size_t last = 0;
            while ((at = row.find('"', at)) != std::string::npos)
            {
                std::size_t const close = row.find('"', at + 1);
                if (close == std::string::npos)
                    break;
                steps.back().line += row.substr(at + 1, close - at - 1);
                at = close + 1;
                last = close;
            }
            if (row.find('}', last) != std::string::npos)
                open = false;
        }
        return steps;
    }

    std::vector<std::string> Words(std::string const& line)
    {
        std::vector<std::string> out;
        std::istringstream in(line);
        std::string w;
        while (in >> w)
            out.push_back(w);
        return out;
    }

    // `key=value`'s value in the line ("" when absent).
    std::string Value(std::string const& line, std::string const& key)
    {
        for (std::string const& w : Words(line))
            if (w.rfind(key + "=", 0) == 0)
                return w.substr(key.size() + 1);
        return {};
    }

    std::string Window(std::uint32_t lead, std::uint32_t stay)
    {
        return std::to_string(lead) + ":" + std::to_string(stay);
    }

    // Every `kind` step posting `tag`: its window is `window`, and its duration (the step's second number) `ms`
    // (0: not checked). Returns how many steps it judged.
    std::uint32_t CheckTag(std::vector<Step> const& steps, char const* kind, std::uint32_t tag,
        std::string const& window, std::uint32_t ms)
    {
        std::uint32_t n = 0;
        for (Step const& s : steps)
        {
            std::vector<std::string> const w = Words(s.line);
            if (w.size() < 3 || w[0] != kind || Value(s.line, "tag") != std::to_string(tag))
                continue;
            ++n;
            if (!window.empty())
                CHECK(Value(s.line, "window") == window);
            if (ms)
                CHECK(w[2] == std::to_string(ms));
        }
        return n;
    }
}

int main()
{
    std::ifstream in(SUNK_BM_DRILL_H);
    std::stringstream buf;
    buf << in.rdbuf();
    std::string const text = buf.str();
    CHECK(!text.empty());
    std::vector<Step> const steps = ProgramSteps(text, "sunken-temple-shapes");
    CHECK(steps.size() > 20);

    // D2 Weaver, heroic Crossed Threads: the echo Lance's ClaimWindow.
    CHECK(CheckTag(steps, "soak", Weaver::TAG_LANCE_CROSSED,
        Window(Weaver::Tune::kCrossedLeadMs, Weaver::Tune::kCrossedStayMs), 0) >= 1);
    // D3 Morphaz, Lucid Dreaming's fire Soak: the window and the cast.
    CHECK(CheckTag(steps, "soak", MorphazHazzas::TAG_LUCID_SOAK,
        Window(MorphazHazzas::Tune::kLucidLeadMs, MorphazHazzas::Tune::kLucidStayMs),
        MorphazHazzas::Tune::kLucidCastMs) >= 2);
    // D5 the Avatar, the carriers' drink: the window and the Drain's cast.
    CHECK(CheckTag(steps, "soak", AvatarOfHakkar::TAG_AV_DRAIN_SOAK,
        Window(AvatarOfHakkar::Tune::kSoakLeadMs, AvatarOfHakkar::Tune::kSoakStayMs),
        AvatarOfHakkar::Tune::kDrainCastMs) >= 2);
    // D6 the Shade, Waking Nightmare's cloud Soak; D6H's bed Soak keeps the same window.
    std::string const nightmare = Window(ShadeOfEranikus::Tune::kNightmareLeadMs,
        ShadeOfEranikus::Tune::kNightmareStayMs);
    CHECK(CheckTag(steps, "soak", ShadeOfEranikus::TAG_SH_NIGHTMARE_SOAK, nightmare,
        ShadeOfEranikus::Tune::kNightmareCastMs) >= 3);
    CHECK(CheckTag(steps, "soak", WakeTheDreamer::TAG_HM_BED, nightmare, 0) >= 1);
    // D1 Dreamscythe, Gale: the channel, the gust count and the gap.
    std::uint32_t gales = 0;
    for (Step const& s : steps)
    {
        std::vector<std::string> const w = Words(s.line);
        if (w.size() < 3 || w[0] != "knock" || Value(s.line, "tag") != std::to_string(Dreamscythe::TAG_GALE_FAR))
            continue;
        ++gales;
        CHECK(w[2] == std::to_string(Dreamscythe::Tune::kGaleChannelMs));
        CHECK(Value(s.line, "n") == std::to_string(Dreamscythe::Tune::kGustCount));
        CHECK(Value(s.line, "gap") == std::to_string(Dreamscythe::Tune::kGustGapMs));
    }
    CHECK(gales >= 2);
    return Report("sunk_drill_parity_test");
}
