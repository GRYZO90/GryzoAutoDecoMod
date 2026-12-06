#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <unordered_map>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <functional>
#include <cstdint>

using namespace geode::prelude;

namespace gryzo::deco {

constexpr float GRID_SIZE = 30.0f;
constexpr float HALF_GRID = 15.0f;
constexpr int MAX_SAFE_OBJECTS = 39000;

enum class DecoStyle {
    Acheron,
    SonicWave,
    Slaughterhouse,
    Balanced
};

enum class GeometryType {
    None,
    FlatSurface,
    StairsUp,
    StairsDown,
    Tunnel,
    TightPassage
};

struct GridCell {
    int gridX = 0;
    int gridY = 0;
    int objectID = 0;
    bool isSolid = false;
    bool isHazard = false;

    bool hasTop = false;
    bool hasBottom = false;
    bool hasLeft = false;
    bool hasRight = false;

    int structureHeight = 0;
    int emptySpaceAbove = 0;
    GeometryType geometry = GeometryType::None;
    int groupId = -1;
};

struct GeometryGroup {
    int id = 0;
    GeometryType type = GeometryType::None;
    std::vector<std::pair<int, int>> cells;
    int startX = 0;
    int startY = 0;
};

struct StyleScores {
    float acheron = 0.0f;
    float sonicWave = 0.0f;
    float slaughterhouse = 0.0f;
    DecoStyle detected = DecoStyle::Balanced;
};

struct DecoPlanItem {
    float x = 0.0f;
    float y = 0.0f;
    int objectID = 0;
    float scale = 1.0f;
    float rotation = 0.0f;
    int zOrder = 1;
};

struct GenerationReport {
    int analyzedBlocks = 0;
    int detectedGroups = 0;
    int plannedObjects = 0;
    int actuallyAddedObjects = 0;
    DecoStyle style = DecoStyle::Balanced;
};

static uint64_t packKey(int x, int y) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) |
           static_cast<uint32_t>(y);
}

static int toGridX(float worldX) {
    return static_cast<int>(std::round((worldX - HALF_GRID) / GRID_SIZE));
}

static int toGridY(float worldY) {
    return static_cast<int>(std::round((worldY - HALF_GRID) / GRID_SIZE));
}

static float toWorldX(int gridX) {
    return static_cast<float>(gridX) * GRID_SIZE + HALF_GRID;
}

static float toWorldY(int gridY) {
    return static_cast<float>(gridY) * GRID_SIZE + HALF_GRID;
}

static bool isHazardID(int id) {
    // Przykładowe ID kolców i pił w GD - rozbuduj według potrzeb
    return id == 8 || id == 9 || id == 39 || id == 103 || id == 1751 || id == 1752;
}

static bool isSolidBlockID(int id) {
    // Podstawowe bloki terenowe / strukturalne
    return !isHazardID(id) && id > 0;
}

class AutoDecoGenerator {
public:
    GenerationReport run(LevelEditorLayer* editor, int maxToAdd = 1500) {
        GenerationReport report;
        if (!editor || !editor->m_objects) {
            log::warn("[GryzoAutoDecoMod] Brak aktywnego LevelEditorLayer lub m_objects.");
            return report;
        }

        // 1. ANALIZA BLOKÓW
        std::unordered_map<uint64_t, GridCell> gridMap;
        int minX = 0, maxX = 0, minY = 0, maxY = 0;
        bool hasAny = false;

        for (auto* obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!obj) continue;
            int id = obj->m_objectID;
            auto pos = obj->getPosition();
            int gx = toGridX(pos.x);
            int gy = toGridY(pos.y);

            if (!hasAny) {
                minX = maxX = gx;
                minY = maxY = gy;
                hasAny = true;
            } else {
                minX = std::min(minX, gx);
                maxX = std::max(maxX, gx);
                minY = std::min(minY, gy);
                maxY = std::max(maxY, gy);
            }

            uint64_t key = packKey(gx, gy);
            auto& cell = gridMap[key];
            cell.gridX = gx;
            cell.gridY = gy;
            cell.objectID = id;
            cell.isHazard = isHazardID(id);
            cell.isSolid = isSolidBlockID(id);
        }

        report.analyzedBlocks = static_cast<int>(gridMap.size());
        if (!hasAny) {
            return report;
        }

        // Wykrywanie sąsiadów, wysokości konstrukcji i pustej przestrzeni nad blokiem
        for (auto& [key, cell] : gridMap) {
            cell.hasTop    = gridMap.contains(packKey(cell.gridX, cell.gridY + 1)) && gridMap[packKey(cell.gridX, cell.gridY + 1)].isSolid;
            cell.hasBottom = gridMap.contains(packKey(cell.gridX, cell.gridY - 1)) && gridMap[packKey(cell.gridX, cell.gridY - 1)].isSolid;
            cell.hasLeft   = gridMap.contains(packKey(cell.gridX - 1, cell.gridY)) && gridMap[packKey(cell.gridX - 1, cell.gridY)].isSolid;
            cell.hasRight  = gridMap.contains(packKey(cell.gridX + 1, cell.gridY)) && gridMap[packKey(cell.gridX + 1, cell.gridY)].isSolid;

            // Wysokość konstrukcji w dół od aktualnego bloku
            int h = cell.isSolid ? 1 : 0;
            int checkY = cell.gridY - 1;
            while (checkY >= minY - 10) {
                auto it = gridMap.find(packKey(cell.gridX, checkY));
                if (it != gridMap.end() && it->second.isSolid) {
                    h++;
                    checkY--;
                } else {
                    break;
                }
            }
            cell.structureHeight = h;

            // Pusta przestrzeń w górę aż do sufitu lub limitu skanowania
            int emptyAbove = 0;
            for (int y = cell.gridY + 1; y <= maxY + 8; ++y) {
                auto it = gridMap.find(packKey(cell.gridX, y));
                if (it != gridMap.end() && it->second.isSolid) {
                    break;
                }
                emptyAbove++;
            }
            cell.emptySpaceAbove = emptyAbove;
        }

        // 2. ANALIZA GEOMETRII (płaskie powierzchnie, schody, tunele, ciasne przejścia)
        std::vector<GeometryGroup> groups;
        int nextGroupId = 0;

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                auto it = gridMap.find(packKey(x, y));
                if (it == gridMap.end() || !it->second.isSolid) continue;

                GridCell& cell = it->second;
                if (cell.groupId != -1) continue;

                // Tunel / ciasne przejście: blok ma otwartą górę, a nad nim w odległości 2-4 kratek jest sufit
                bool hasCeilingAbove = false;
                int gapToCeiling = 0;
                for (int cy = y + 1; cy <= y + 5; ++cy) {
                    auto ceilIt = gridMap.find(packKey(x, cy));
                    if (ceilIt != gridMap.end() && ceilIt->second.isSolid && !ceilIt->second.hasBottom) {
                        hasCeilingAbove = true;
                        gapToCeiling = cy - y - 1;
                        break;
                    }
                }

                if (!cell.hasTop && hasCeilingAbove && gapToCeiling <= 2) {
                    GeometryGroup grp;
                    grp.id = nextGroupId++;
                    grp.type = GeometryType::TightPassage;
                    grp.startX = x;
                    grp.startY = y;
                    grp.cells.push_back({x, y});
                    cell.geometry = GeometryType::TightPassage;
                    cell.groupId = grp.id;
                    groups.push_back(std::move(grp));
                    continue;
                }

                if (!cell.hasTop && hasCeilingAbove && gapToCeiling <= 4) {
                    GeometryGroup grp;
                    grp.id = nextGroupId++;
                    grp.type = GeometryType::Tunnel;
                    grp.startX = x;
                    grp.startY = y;
                    grp.cells.push_back({x, y});
                    cell.geometry = GeometryType::Tunnel;
                    cell.groupId = grp.id;
                    groups.push_back(std::move(grp));
                    continue;
                }

                // Schody w górę: (x, y), (x+1, y+1), (x+2, y+2)...
                if (!cell.hasTop &&
                    gridMap.contains(packKey(x + 1, y + 1)) && gridMap[packKey(x + 1, y + 1)].isSolid &&
                    gridMap.contains(packKey(x + 2, y + 2)) && gridMap[packKey(x + 2, y + 2)].isSolid) {
                    GeometryGroup grp;
                    grp.id = nextGroupId++;
                    grp.type = GeometryType::StairsUp;
                    grp.startX = x;
                    grp.startY = y;
                    int cx = x, cy = y;
                    while (gridMap.contains(packKey(cx, cy)) && gridMap[packKey(cx, cy)].isSolid && gridMap[packKey(cx, cy)].groupId == -1) {
                        gridMap[packKey(cx, cy)].geometry = GeometryType::StairsUp;
                        gridMap[packKey(cx, cy)].groupId = grp.id;
                        grp.cells
