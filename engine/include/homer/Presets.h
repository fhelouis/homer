// FCP HOMER - preset di fabbrica. FILE GENERATO da tools/gen-presets.py (sorgente: presets.json): non modificarlo a mano.
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only (vedi LICENSE.txt e NOTICE.txt)
#pragma once
#include <cstddef>
#include <string>

#include "homer/Homer.h"

namespace homer {

struct PresetValue { const char* id; double value; };
struct Preset {
    const char* name;
    const char* group;
    const char* description;
    bool fc;                 // tra i preset di Feliciano Chiriaco
    PresetValue values[16];  // fino a 15 valori + chiusura; gli altri restano quelli di partenza
};

inline const Preset* presets(size_t& n) {
    static const Preset p[] = {
        {"Init", "", "Neutral: no effect on the signal", false, {{nullptr, 0}}},
        {"Mix Clarity", "Mix bus", "More detail and depth on a whole mix", true, {{"process", 2}, {"tune", 3500}, {"bass", 2}, {"bassComp", 3}, {"intensity", 5.7}, {"lcFreq", 9000}, {"expander", 6.5}, {nullptr, 0}}},
        {"Rap mix open", "Mix bus", "Open, clear rap mix with a tight low end", true, {{"process", 1.7}, {"tune", 3200}, {"bass", 3}, {"bassComp", 4}, {"intensity", 5.4}, {"lcFreq", 11000}, {"expander", 5.5}, {"monoBass", 1}, {"monoFreq", 150}, {nullptr, 0}}},
        {"Gentle depth", "Mix bus", "Subtle depth, nothing obvious", false, {{"process", 0.8}, {"tune", 4500}, {"bass", -2}, {"expander", 4.5}, {nullptr, 0}}},
        {"Italian rap master", "Mastering", "Air and punch, esses untouched, bass mono", true, {{"process", 0.8}, {"tune", 4200}, {"bass", 2.5}, {"bassComp", 3}, {"intensity", 5.1}, {"lcFreq", 12500}, {"expander", 4.5}, {"monoBass", 1}, {"monoFreq", 140}, {nullptr, 0}}},
        {"Master Sparkle", "Mastering", "Gentle air and focus for mastering", true, {{"process", 0.8}, {"tune", 5000}, {"intensity", 5.7}, {"lcFreq", 14000}, {"expander", 5.5}, {"monoBass", 1}, {nullptr, 0}}},
        {"Electronic master wide", "Mastering", "Wide highs, solid mono low end", false, {{"process", 0.8}, {"tune", 5000}, {"bass", 3}, {"bassComp", 4}, {"intensity", 5.4}, {"lcFreq", 14000}, {"expander", 7.5}, {"monoBass", 1}, {"monoFreq", 160}, {nullptr, 0}}},
        {"Acoustic master natural", "Mastering", "Natural openness for acoustic and classical music", false, {{"process", 0.4}, {"tune", 6000}, {"bass", -1.5}, {"intensity", 4.6}, {"lcFreq", 16000}, {"expander", 3}, {"adaptive", 80}, {nullptr, 0}}},
        {"Rap vocal front", "Vocals", "Rap voice forward and intelligible, esses as recorded", true, {{"process", 2.3}, {"tune", 2800}, {"intensity", 5.7}, {"lcFreq", 6500}, {"essGuard", 100}, {nullptr, 0}}},
        {"Vocal Presence", "Vocals", "Voice forward without harsh esses", true, {{"process", 2.5}, {"tune", 2400}, {"intensity", 6.2}, {"lcFreq", 4500}, {"essGuard", 100}, {nullptr, 0}}},
        {"Sung vocal air", "Vocals", "Air on sung vocals", false, {{"process", 1.4}, {"tune", 3500}, {"intensity", 6.5}, {"lcFreq", 10000}, {nullptr, 0}}},
        {"Podcast voice", "Vocals", "Clear spoken voice at low listening levels", false, {{"process", 1.9}, {"tune", 2200}, {"bass", -2}, {"bassComp", 3}, {"intensity", 5.1}, {"lcFreq", 5000}, {"adaptive", 80}, {"listen", 70}, {nullptr, 0}}},
        {"Tight Kick", "Drums and bass", "Dry, punchy low end for kick and 808", true, {{"process", 2.6}, {"bass", 6}, {"bassComp", 5}, {"tune", 4000}, {nullptr, 0}}},
        {"808 Round", "Drums and bass", "Round, steady 808", true, {{"process", 1.1}, {"bass", -5}, {"bassComp", 6}, {"tune", 7000}, {nullptr, 0}}},
        {"Drum bus snap", "Drums and bass", "Snap and detail on the drum bus", false, {{"process", 2}, {"tune", 3000}, {"bass", 4}, {"bassComp", 4}, {"intensity", 5.7}, {"lcFreq", 8000}, {"expander", 5.5}, {nullptr, 0}}},
        {"Soft Deep Low", "Drums and bass", "Round, deep low end", false, {{"process", 1.5}, {"bass", -6}, {"bassComp", 4}, {"tune", 6000}, {nullptr, 0}}},
        {"Acoustic guitar shine", "Instruments", "Sparkle and width on acoustic guitar", true, {{"process", 1.7}, {"tune", 3000}, {"bass", -2}, {"intensity", 5.9}, {"lcFreq", 9000}, {"expander", 6.5}, {nullptr, 0}}},
        {"Wide Synths", "Instruments", "Wider image, bass stays mono", false, {{"process", 1.4}, {"tune", 3000}, {"expander", 11.5}, {"monoFreq", 200}, {"monoBass", 1}, {nullptr, 0}}},
        {"Piano depth", "Instruments", "Depth and body on piano", false, {{"process", 1.4}, {"tune", 4000}, {"bass", -3}, {"bassComp", 2}, {"intensity", 5.1}, {"lcFreq", 12000}, {"expander", 5.5}, {nullptr, 0}}},
        {"Vinyl and cassette revive", "Restoration", "Brings back life to vinyl and tape transfers", true, {{"process", 3.2}, {"tune", 2500}, {"bass", -3}, {"bassComp", 3}, {"intensity", 6.2}, {"lcFreq", 7000}, {"expander", 4.5}, {"monoBass", 1}, {nullptr, 0}}},
        {"Old Recording", "Restoration", "Brings back clarity to dull recordings", false, {{"process", 3.8}, {"tune", 2000}, {"intensity", 6.8}, {"lcFreq", 6000}, {"bass", -2}, {nullptr, 0}}},
        {"Tame Bright", "Restoration", "Calms over-bright material (high Tune, high Process)", false, {{"process", 2}, {"tune", 11000}, {"bass", -2}, {nullptr, 0}}},
    };
    n = sizeof(p) / sizeof(p[0]);
    return p;
}

inline bool applyPreset(const std::string& name, Params& out) {
    size_t n = 0;
    const Preset* ps = presets(n);
    for (size_t i = 0; i < n; ++i)
        if (name == ps[i].name) {
            out = Params();
            for (const PresetValue& v : ps[i].values) {
                if (!v.id) break;
                out.set(v.id, v.value);
            }
            return true;
        }
    return false;
}

}  // namespace homer
