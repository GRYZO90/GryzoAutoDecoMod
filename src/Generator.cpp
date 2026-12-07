#include "Generator.hpp"

#include <Geode/Geode.hpp>

#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <algorithm>
#include <random>

using namespace geode::prelude;

namespace gryzo::deco {

uint64_t packKey(int x, int y) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) | static_cast<uint32_t>(y);
}

int toGridX(float worldX) { return static_cast<int>(std::round(worldX / GRID_SIZE)); }
int toGridY(float worldY) { return static_cast<int>(std::round(worldY / GRID_SIZE)); }
float toWorldX(int gridX) { return gridX * GRID_SIZE; }
float toWorldY(int gridY) { return gridY * GRID_SIZE; }

bool isHazardID(int id) {
    static const std::unordered_set<int> hazards = {8, 39, 103, 392, 393, 394};
    return hazards.contains(id);
}

bool isSolidBlockID(int id) {
    return id == 1 || id == 2 || id == 3 || id == 4 || id == 5 || id == 6 || id == 7;
}

bool isDecoId(int id) {
    return id >= 175 && id <= 179;
}

DecoStyle styleFromPresetName(const std::string& name) {
    if (name == "Acheron") return DecoStyle::Acheron;
    if (name == "Sonic Wave" || name == "SonicWave") return DecoStyle::SonicWave;
    if (name == "Slaughterhouse") return DecoStyle::Slaughterhouse;
    return DecoStyle::Balanced;
}

const char* styleToString(DecoStyle style) {
    switch (style) {
        case DecoStyle::Acheron: return "Acheron";
        case DecoStyle::SonicWave: return "Sonic Wave";
        case DecoStyle::Slaughterhouse: return "Slaughterhouse";
        default: return "Balanced";
    }
}

StyleScores AutoDecoGenerator::evaluateStyle(
    const std::vector<GridCell>& cells,
    const std::vector<GeometryGroup>& groups) const
{
    StyleScores scores;
    int tight = 0, tunnels = 0, stairs = 0, flats = 0;

    for (auto const& g : groups) {
        if (g.type == GeometryType::TightPassage) tight++;
        else if (g.type == GeometryType::Tunnel) tunnels++;
        else if (g.type == GeometryType::StairsUp || g.type == GeometryType::StairsDown) stairs++;
        else if (g.type == GeometryType::FlatSurface) flats++;
    }

    scores.acheron = tight * 3.0f + tunnels * 2.0f;
    scores.sonicWave = stairs * 3.0f + flats * 
