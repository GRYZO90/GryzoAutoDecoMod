#include "Generator.hpp"

#include <Geode/Geode.hpp>

#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <functional>
#include <random>

using namespace geode::prelude;

namespace gryzo::deco {

namespace {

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

}  // anonymous namespace

// ---------------------------------------------------------------------------
//  Public helpers
// ---------------------------------------------------------------------------
uint64_t packKey(int x, int y) { return ::gryzo::deco::packKey(x, y); }
int toGridX(float worldX) { return ::gryzo::deco::toGridX(worldX); }
int toGridY(float worldY) { return ::gryzo::deco::toGridY(worldY); }
float toWorldX(int gridX) { return ::gryzo::deco::toWorldX(gridX); }
float toWorldY(int gridY) { return ::gryzo::deco::toWorldY(gridY); }
bool isHazardID(int id) { return ::gryzo::deco::isHazardID(id); }
bool isSolidBlockID(int id) { return ::gryzo::deco::isSolidBlockID(id); }
bool isDecoId(int id) { return ::gryzo::deco::isDecoId(id); }
const char* styleToString(DecoStyle style) { return ::gryzo::deco::styleToString(style); }

// ---------------------------------------------------------------------------
//  Generator
// ---------------------------------------------------------------------------
StyleScores AutoDecoGenerator::evaluateStyle(
    const std::vector<GridCell>& cells,
    const std::vector<GeometryGroup>& groups) const
{
    StyleScores scores;
    int tight = 0, tunnels = 0, stairs = 0, flats = 0, high = 0;

    for (auto const& g : groups) {
        if (g.type == GeometryType::TightPassage) tight++;
        else if (g.type == GeometryType::Tunnel) tunnels++;
        else if (g.type == GeometryType::StairsUp || g.type == GeometryType::StairsDown) stairs++;
        else if (g.type == GeometryType::FlatSurface) flats++;
    }
    for (auto const& c : cells) {
        if (c.structureHeight >= 4) high++;
    }

    scores.acheron = tight * 3.0f + tunnels * 2.0f + high * 1.5f;
    scores.sonicWave = stairs * 3.0f + flats * 1.5f;
    scores.slaughterhouse = flats * 2.5f + high * 2.0f + stairs * 1.0f;

    float best = std::max({scores.acheron, scores.sonicWave, scores.slaughterhouse});
    if (best < 2.0f) {
        scores.detected = DecoStyle::Balanced;
    } else if (scores.acheron >= scores.sonicWave && scores.acheron >= scores.slaughterhouse) {
        scores.detected = DecoStyle::Acheron;
    } else if (scores.sonicWave >= scores.slaughterhouse) {
        scores.detected = DecoStyle::SonicWave;
    } else {
        scores.detected = DecoStyle::Slaughterhouse;
    }
    return scores;
}

std::vector<DecoPlanItem> AutoDecoGenerator::planDecorations(
    const std::vector<GeometryGroup>& groups,
    DecoStyle style,
    int maxToAdd,
    float density,
    uint32_t seed) const
{
    std::vector<DecoPlanItem> plan;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(0.f, 1.f);

    for (auto const& group : groups) {
        for (auto const& [gx, gy] : group.cells) {
            if (plan.size() >= static_cast<size_t>(maxToAdd)) break;
            if (dist(rng) > density) continue;

            DecoPlanItem item;
            item.x = toWorldX(gx);
            item.y = toWorldY(gy);
            item.zOrder = 1;

            switch (style) {
                case DecoStyle::Acheron:
                    item.objectID = (group.type == GeometryType::TightPassage) ? 175 : 176;
                    item.scale = 0.8f;
                    break;
                case DecoStyle::SonicWave:
                    item.objectID = (group.type == GeometryType::StairsUp || group.type == GeometryType::StairsDown) ? 177 : 178;
                    item.rotation = (group.type == GeometryType::StairsUp) ? -45.f : 45.f;
                    item.scale = 1.0f;
                    break;
                case DecoStyle::Slaughterhouse:
                    item.objectID = 179;
                    item.scale = 1.1f;
                    break;
                default:
                    item.objectID = 175;
                    item.scale = 1.0f;
                    break;
            }
            plan.push_back(item);
        }
    }
    return plan;
}

RunResult AutoDecoGenerator::runWithOptions(Options const& opt) {
    RunResult report;
    auto lel = LevelEditorLayer::get();
    if (!lel) {
        report.ok = false;
        report.message = "Editor not open";
        return report;
    }

    // 1. Zbierz obiekty i zbuduj siatkę
    std::unordered_map<uint64_t, GridCell> grid;
    auto all = lel->getAllObjects();
    if (all) {
        for (unsigned i = 0; i < all->count(); ++i) {
            auto obj = static_cast<GameObject*>(all->objectAtIndex(i));
            if (!obj || isDecoId(obj->m_objectID)) continue;

            int gx = toGridX(obj->getPositionX());
            int gy = toGridY(obj->getPositionY());
            auto key = packKey(gx, gy);

            GridCell& cell = grid[key];
            cell.gridX = gx;
            cell.gridY = gy;
            cell.objectID = obj->m_objectID;
            cell.isSolid = isSolidBlockID(obj->m_objectID);
            cell.isHazard = isHazardID(obj->m_objectID);
        }
    }

    report.analyzedBlocks = static_cast<int>(grid.size());

    // 2. Sąsiedzi + wysokość + puste przestrzenie
    for (auto& [key, cell] : grid) {
        cell.hasTop    = grid.contains(packKey(cell.gridX, cell.gridY + 1));
        cell.hasBottom = grid.contains(packKey(cell.gridX, cell.gridY - 1));
        cell.hasLeft   = grid.contains(packKey(cell.gridX - 1, cell.gridY));
        cell.hasRight  = grid.contains(packKey(cell.gridX + 1, cell.gridY));

        int h = 0;
        for (int y = cell.gridY; y >= cell.gridY - 10; --y) {
            if (grid.contains(packKey(cell.gridX, y)) && grid[packKey(cell.gridX, y)].isSolid) h++;
            else break;
        }
        cell.structureHeight = h;

        int empty = 0;
        for (int y = cell.gridY + 1; y <= cell.gridY + 8; ++y) {
            if (!grid.contains(packKey(cell.gridX, y))) empty++;
            else break;
        }
        cell.emptySpaceAbove = empty;
    }

    // 3. Grupowanie geometrii (uproszczone)
    std::vector<GeometryGroup> groups;
    int groupId = 0;
    for (auto& [key, cell] : grid) {
        if (!cell.isSolid || cell.groupId != -1) continue;

        GeometryGroup g;
        g.id = groupId++;
        g.startX = cell.gridX;
        g.startY = cell.gridY;

        if (cell.emptySpaceAbove <= 2) g.type = GeometryType::TightPassage;
        else if (cell.emptySpaceAbove <= 4) g.type = GeometryType::Tunnel;
        else if (!cell.hasTop) g.type = GeometryType::FlatSurface;
        else g.type = GeometryType::None;

        g.cells.emplace_back(cell.gridX, cell.gridY);
        cell.groupId = g.id;
        cell.geometry = g.type;
        groups.push_back(std::move(g));
    }
    report.detectedGroups = static_cast<int>(groups.size());

    // 4. Styl
    auto scores = evaluateStyle({}, groups); // uproszczone
    DecoStyle style = scores.detected;
    if (!opt.preset.empty()) style = styleFromPresetName(opt.preset);
    if (!opt.presetOverride.empty()) style = styleFromPresetName(opt.presetOverride);
    report.styleName = styleToString(style);

    // 5. Plan dekoracji
    auto plan = planDecorations(groups, style, opt.maxToAdd, opt.density, opt.seed);
    report.plannedObjects = static_cast<int>(plan.size());

    // 6. Stawianie obiektów
    int before = all ? all->count() : 0;
    for (auto const& item : plan) {
        auto obj = lel->createObject(item.objectID, {item.x, item.y}, false);
        if (!obj) continue;
        obj->setScale(item.scale);
        obj->setRotation(item.rotation);
        obj->setZOrder(item.zOrder);
    }
    int after = lel->getAllObjects() ? lel->getAllObjects()->count() : before;
    report.actuallyAddedObjects = after - before;
    report.ok = report.actuallyAddedObjects > 0;
    report.message = fmt::format("Added {} objects (style: {})", report.actuallyAddedObjects, report.styleName);

    return report;
}

RunResult AutoDecoGenerator::run(LevelEditorLayer* editor, int maxToAdd, bool selectedOnly) {
    Options opt;
    opt.maxToAdd = maxToAdd;
    opt.selectedOnly = selectedOnly;
    return runWithOptions(opt);
}

// ---------------------------------------------------------------------------
//  Entry points used by Bridge
// ---------------------------------------------------------------------------
RunResult decorateEditor(Options const& opt) {
    AutoDecoGenerator gen;
    return gen.runWithOptions(opt);
}

RunResult removeDeco(bool undoLast) {
    // Prosta wersja — Bridge ma własną implementację z tagowaniem
    RunResult res;
    res.message = "Use Bridge removeDeco";
    res.ok = false;
    return res;
}

}  // namespace gryzo::deco
