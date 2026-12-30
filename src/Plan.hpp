#pragma once

// La logique du mod, sans rien de Geode : quels objectifs faire, dans quel ordre,
// et lesquels une tentative valide.

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace obj100 {

struct Run {
    float from; // pourcentage de départ (0 = début du niveau)
    float to;   // pourcentage à atteindre (100 = finir le niveau)
    int stage;  // numéro d'étape : 1, 2, 3...
};

// Deux pourcentages plus proches que ça désignent le même endroit.
inline constexpr float samePoint = 1.f;

// Le pourcentage affiché : coupé comme dans le jeu (74,6 % s'affiche 74 %), avec
// une petite marge pour les calculs qui tombent à 74,999.
inline int shownPercent(float percent) {
    return static_cast<int>(percent + 0.05f);
}

// Trie les start pos, retire les doublons et celles collées à 0 % ou 100 %.
inline std::vector<float> cleanPercents(std::vector<float> percents) {
    std::sort(percents.begin(), percents.end());
    std::vector<float> result;
    for (float percent : percents) {
        if (percent < samePoint || percent > 99.5f) continue;
        if (!result.empty() && percent - result.back() < samePoint) continue;
        result.push_back(percent);
    }
    return result;
}

// Mode normal, avec des start pos à 50 et 75 : 75-100, 50-100, 0-100.
// Mode Blitzkrieg complet : 75-100, 50-75, 0-50, puis 50-100, 0-75, puis 0-100.
inline std::vector<Run> makePlan(std::vector<float> const& startPercents, bool blitzkrieg) {
    std::vector<Run> plan;
    auto points = cleanPercents(startPercents);
    if (points.empty()) return plan;

    points.insert(points.begin(), 0.f);
    points.push_back(100.f);
    int const segments = static_cast<int>(points.size()) - 1;

    if (blitzkrieg) {
        for (int size = 1; size <= segments; ++size) {
            for (int first = segments - size; first >= 0; --first) {
                plan.push_back({ points[first], points[first + size], size });
            }
        }
    }
    else {
        for (int first = segments - 1; first >= 0; --first) {
            plan.push_back({ points[first], 100.f, segments - first });
        }
    }
    return plan;
}

// Nom sous lequel un objectif réussi est enregistré, par exemple "75-100".
inline std::string runKey(Run const& run) {
    return std::to_string(shownPercent(run.from)) + "-" + std::to_string(shownPercent(run.to));
}

inline std::string runText(Run const& run) {
    return std::to_string(shownPercent(run.from)) + "% - " + std::to_string(shownPercent(run.to)) + "%";
}

// Premier objectif pas encore réussi, ou -1 si tout est fait.
inline int currentRun(std::vector<Run> const& plan, std::set<std::string> const& done) {
    for (int i = 0; i < static_cast<int>(plan.size()); ++i) {
        if (!done.count(runKey(plan[i]))) return i;
    }
    return -1;
}

// Une tentative partie de `from` et arrivée à `reached` valide tous les objectifs
// qu'elle contient. Renvoie true si au moins un nouvel objectif est validé.
inline bool applyAttempt(
    std::vector<Run> const& plan, std::set<std::string>& done, float from, float reached
) {
    bool changed = false;
    for (auto const& run : plan) {
        bool startsEarlyEnough = from < run.from + samePoint;
        bool goesFarEnough = reached >= run.to;
        if (startsEarlyEnough && goesFarEnough) {
            changed = done.insert(runKey(run)).second || changed;
        }
    }
    return changed;
}

} // namespace obj100
