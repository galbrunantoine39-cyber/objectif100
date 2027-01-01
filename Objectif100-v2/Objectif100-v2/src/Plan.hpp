#pragma once

// La méthode Blitzkrieg, séparée du jeu pour pouvoir la tester.
//
// Les « bornes » d'un niveau sont 0 %, chaque start pos, puis 100 %.
// Étape 1 : chaque morceau entre deux bornes voisines.
// Étape 2 : les morceaux qui en couvrent deux. Et ainsi de suite jusqu'à 0-100.
// Les runs d'une étape se font dans l'ordre qu'on veut ; l'étape suivante
// s'ouvre quand ils sont tous réussis.

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <numeric>
#include <string>
#include <vector>

namespace obj100 {

// Le jeu fait apparaître le joueur très légèrement derrière la start pos.
inline constexpr float startTolerance = 0.1f;
inline constexpr float epsilon = 0.01f;

struct Run {
    int first; // borne de départ
    int last;  // borne d'arrivée
    int stage; // nombre de morceaux couverts, à partir de 1
};

struct Record {
    bool done = false;
    int tries = 0;
    float bestFrom = 0.f;
    float bestTo = 0.f;
};

struct Outcome {
    int run = -1;        // run qui a reçu l'essai, -1 = aucun
    bool passed = false; // réussi pour la première fois
    int stageDone = 0;   // étape terminée par cet essai, 0 = aucune
};

// Les start pos qui comptent, triées : renvoie leurs places dans `percents`.
// Celles du tout début, de la toute fin ou au même endroit qu'une autre sont
// écartées.
inline std::vector<std::size_t> usableStarts(std::vector<float> const& percents) {
    std::vector<std::size_t> order(percents.size());
    std::iota(order.begin(), order.end(), std::size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return percents[a] < percents[b];
    });

    std::vector<std::size_t> kept;
    for (auto index : order) {
        float percent = percents[index];
        if (percent <= startTolerance || percent >= 100.f - startTolerance) continue;
        if (!kept.empty() && percent - percents[kept.back()] <= startTolerance) continue;
        kept.push_back(index);
    }
    return kept;
}

// Tous les runs d'un niveau à `bounds` bornes, rangés par étape puis par départ.
inline std::vector<Run> makeRuns(int bounds) {
    std::vector<Run> runs;
    if (bounds < 3) return runs; // aucune start pos : rien à faire
    for (int stage = 1; stage < bounds; ++stage) {
        for (int first = 0; first + stage < bounds; ++first) {
            runs.push_back({ first, first + stage, stage });
        }
    }
    return runs;
}

// Première étape qui a encore un run à faire, 0 = tout est réussi.
inline int openStage(std::vector<Run> const& runs, std::vector<Record> const& records) {
    for (std::size_t i = 0; i < runs.size(); ++i) {
        if (!records[i].done) return runs[i].stage;
    }
    return 0;
}

// Un essai parti de `from` % et arrêté à `to` % réussit-il ce run ?
inline bool passes(std::vector<float> const& bounds, Run const& run, float from, float to) {
    return from <= bounds[run.first] + startTolerance && to + epsilon >= bounds[run.last];
}

// L'essai a-t-il joué une partie de ce run ?
inline bool touches(std::vector<float> const& bounds, Run const& run, float from, float to) {
    return std::min(to, bounds[run.last]) - std::max(from, bounds[run.first]) > epsilon;
}

// Le run de l'étape qui reçoit l'essai, comme Blitzkrieg : un run pas encore
// réussi d'abord, puis celui qui commence juste avant le départ de l'essai.
inline int pickRun(
    std::vector<float> const& bounds, std::vector<Run> const& runs,
    std::vector<Record> const& records, int stage, float from, float to
) {
    int best = -1;
    for (int i = 0; i < static_cast<int>(runs.size()); ++i) {
        if (runs[i].stage != stage || !touches(bounds, runs[i], from, to)) continue;
        if (best < 0) {
            best = i;
            continue;
        }

        bool open = !records[i].done;
        if (open == records[best].done) { // l'un est à faire, l'autre déjà réussi
            if (open) best = i;
            continue;
        }

        float start = bounds[runs[i].first];
        float bestStart = bounds[runs[best].first];
        bool before = start <= from + startTolerance;
        bool bestBefore = bestStart <= from + startTolerance;
        bool better = before != bestBefore ? before
                    : before ? start > bestStart
                             : start < bestStart;
        if (better) best = i;
    }
    return best;
}

// Enregistre un essai parti de `from` % et arrêté à `to` %.
inline Outcome applyAttempt(
    std::vector<float> const& bounds, std::vector<Run> const& runs,
    std::vector<Record>& records, float from, float to
) {
    Outcome outcome;
    int stage = openStage(runs, records);
    if (stage == 0) return outcome;

    outcome.run = pickRun(bounds, runs, records, stage, from, to);
    if (outcome.run < 0) return outcome;

    auto& record = records[outcome.run];
    record.tries++;
    if (to - from > record.bestTo - record.bestFrom) {
        record.bestFrom = from;
        record.bestTo = to;
    }

    if (record.done || !passes(bounds, runs[outcome.run], from, to)) return outcome;
    record.done = true;
    outcome.passed = true;
    if (openStage(runs, records) != stage) outcome.stageDone = stage;
    return outcome;
}

inline std::string percentText(float percent) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%.2f%%", static_cast<double>(percent));
    return buffer;
}

inline std::string runText(std::vector<float> const& bounds, Run const& run) {
    return percentText(bounds[run.first]) + " - " + percentText(bounds[run.last]);
}

} // namespace obj100
