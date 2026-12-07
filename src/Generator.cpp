#include "Generator.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <functional>

using namespace geode::prelude;

namespace gryzo::deco {

namespace {

struct PlacedRecord {
    std::vector<GameObject*> objects;
};

std::vector<PlacedRecord> g_history;

bool isSolidAt(const std::unordered_map<uint64_t, GridCell>& gridMap, int x, int y) {
    auto it = gridMap.find(packKey(x, y));
    return it != gridMap.end() && it->second.isSolid;
}

DecoStyle styleFromPresetName(const std::string& name) {
    if (name == "Acheron") return DecoStyle::Acheron;
    if (name == "Sonic Wave") return DecoStyle::SonicWave;
    if (name == "Slaughterhouse") return DecoStyle::Slaughterhouse;
    if (name == "Balanced") return DecoStyle::Balanced;
    return DecoStyle::Balanced;
}

} // namespace

uint64_t packKey(int x, int y) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) |
           static_cast<uint32_t>(y);
}

int toGridX(float worldX) {
    return static_cast<int>(std::round((worldX - HALF_GRID) / GRID_SIZE));
}

int toGridY(float worldY) {
    return static_cast<int>(std::round((worldY - HALF_GRID) / GRID_SIZE));
}

float toWorldX(int gridX) {
    return static_cast<float>(gridX) * GRID_SIZE + HALF_GRID;
}

float toWorldY(int gridY) {
    return static_cast<float>(gridY) * GRID_SIZE + HALF_GRID;
}

bool isHazardID(int id) {
    return id == 8 || id == 9 || id == 39 || id == 103 || id == 1751 || id == 1752;
}

bool isSolidBlockID(int id) {
    return !isHazardID(id) && !isDecoId(id) && id > 0;
}

bool isDecoId(int id) {
    return id == 175 || id == 176 || id == 177 || id == 178 || id == 179;
}

const char* styleToString(DecoStyle style) {
    switch (style) {
        case DecoStyle::Acheron: return "Acheron";
        case DecoStyle::SonicWave: return "Sonic Wave";
        case DecoStyle::Slaughterhouse: return "Slaughterhouse";
        default: return "Balanced";
    }
}

RunResult decorateEditor(Options const& opt) {
    AutoDecoGenerator gen;
    return gen.runWithOptions(opt);
}

RunResult removeDeco(bool undoLast) {
    RunResult res;
    auto* editor = LevelEditorLayer::get();
    if (!editor || !editor->m_objects) {
        res.ok = false;
        res.message = "Brak aktywnego edytora poziomu.";
        return res;
    }

    int before = static_cast<int>(editor->m_objects->count());
    int removed = 0;

    if (undoLast) {
        if (g_history.empty()) {
            res.ok = false;
            res.message = "Brak ostatniej generacji do cofniecia.";
            return res;
        }
        auto batch = std::move(g_history.back());
        g_history.pop_back();
        for (auto* obj : batch.objects) {
            if (obj && editor->m_objects->containsObject(obj)) {
                editor->removeObject(obj, false);
                removed++;
            }
        }
    } else {
        std::vector<GameObject*> toRemove;
        for (auto* obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (obj && isDecoId(obj->m_objectID)) {
                toRemove.push_back(obj);
            }
        }
        for (auto* obj : toRemove) {
            editor->removeObject(obj, false);
            removed++;
        }
        g_history.clear();
    }

    int after = static_cast<int>(editor->m_objects->count());
    res.actuallyAddedObjects = after - before;
    res.ok = true;
    res.message = fmt::format("Usunieto obiektow: {}", removed);
    return res;
}

StyleScores AutoDecoGenerator::evaluateStyle(
    const std::vector<GridCell>& cells,
    const std::vector<GeometryGroup>& groups
) const {
    StyleScores scores;
    int tightCount = 0;
    int tunnelCount = 0;
    int stairsCount = 0;
    int flatCount = 0;
    int highStructures = 0;

    for (const auto& grp : groups) {
        switch (grp.type) {
            case GeometryType::TightPassage: tightCount++; break;
            case GeometryType::Tunnel: tunnelCount++; break;
            case GeometryType::StairsUp:
            case GeometryType::StairsDown: stairsCount++; break;
            case GeometryType::FlatSurface: flatCount++; break;
            default: break;
        }
    }

    for (const auto& cell : cells) {
        if (cell.structureHeight >= 5) {
            highStructures++;
        }
    }

    scores.slaughterhouse = tightCount * 3.0f + tunnelCount * 2.0f + highStructures * 0.4f;
    scores.sonicWave      = stairsCount * 2.5f + flatCount * 1.2f;
    scores.acheron        = highStructures * 1.1f + flatCount * 1.5f + tightCount * 1.5f;

    if (scores.slaughterhouse >= scores.sonicWave && scores.slaughterhouse >= scores.acheron && scores.slaughterhouse > 2.0f) {
        scores.detected = DecoStyle::Slaughterhouse;
    } else if (scores.sonicWave >= scores.acheron && scores.sonicWave > 2.0f) {
        scores.detected = DecoStyle::SonicWave;
    } else if (scores.acheron > 2.0f) {
        scores.detected = DecoStyle::Acheron;
    } else {
        scores.detected = DecoStyle::Balanced;
    }

    return scores;
}

std::vector<DecoPlanItem> AutoDecoGenerator::planDecorations(
    const std::vector<GeometryGroup>& groups,
    DecoStyle style,
    int maxToAdd,
    float density,
    uint32_t seed
) const {
    std::vector<DecoPlanItem> plan;
    if (maxToAdd <= 0) return plan;

    float clampedDensity = std::clamp(density, 0.05f, 1.0f);
    plan.reserve(groups.size() * 2);

    for (const auto& grp : groups) {
        if (static_cast<int>(plan.size()) >= maxToAdd) break;
        if (grp.cells.empty()) continue;

        size_t groupSeed = std::hash<int>{}(grp.startX) ^
                           (std::hash<int>{}(grp.startY) << 1) ^
                           static_cast<size_t>(grp.type) ^
                           static_cast<size_t>(seed);

        int decoID = 175;
        float scale = 1.0f;
        int zOrder = 2;

        switch (style) {
            case DecoStyle::Slaughterhouse:
                decoID = (groupSeed % 2 == 0) ? 175 : 176;
                scale = 0.85f;
                zOrder = 3;
                break;
            case DecoStyle::SonicWave:
                decoID = (groupSeed % 2 == 0) ? 177 : 178;
                scale = 1.0f;
                zOrder = 2;
                break;
            case DecoStyle::Acheron:
                decoID = (groupSeed % 2 == 0) ? 175 : 179;
                scale = 0.9f;
                zOrder = 2;
                break;
            case DecoStyle::Balanced:
            default:
                decoID = 175;
                scale = 1.0f;
                zOrder = 2;
                break;
        }

        for (size_t i = 0; i < grp.cells.size(); ++i) {
            if (static_cast<int>(plan.size()) >= maxToAdd) break;

            size_t itemHash = (groupSeed * 1315423911u) ^ (i * 2654435761u);
            float roll = static_cast<float>(itemHash % 1000u) / 1000.0f;
            if (roll > clampedDensity && i != 0) {
                continue;
            }

            int gx = grp.cells[i].first;
            int gy = grp.cells[i].second;

            float rot = 0.0f;
            if (grp.type == GeometryType::StairsUp) rot = -45.0f;
            else if (grp.type == GeometryType::StairsDown) rot = 45.0f;

            DecoPlanItem item;
            item.x = toWorldX(gx);
            item.y = toWorldY(gy);
            item.objectID = decoID;
            item.scale = scale;
            item.rotation = rot;
            item.zOrder = zOrder;
            plan.push_back(item);
        }
    }

    return plan;
}

RunResult AutoDecoGenerator::runWithOptions(Options const& opt) {
    auto* editor = LevelEditorLayer::get();
    if (!editor || !editor->m_objects) {
        RunResult res;
        res.ok = false;
        res.message = "Brak aktywnego edytora poziomu.";
        return res;
    }

    if (opt.replaceLast && !g_history.empty()) {
        removeDeco(true);
    }

    int limit = std::max(opt.maxToAdd, opt.maxObjects);
    RunResult report = run(editor, limit, opt.selectedOnly);
    if (!report.ok) return report;

    // 1. ANALIZA BLOKÓW
    std::unordered_map<uint64_t, GridCell> gridMap;
    int minX = 0, maxX = 0, minY = 0, maxY = 0;
    bool hasAny = false;

    for (auto* obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!obj) continue;
        if (opt.selectedOnly && !obj->m_isSelected) continue;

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
        report.message = "Nie znaleziono blokow do przeanalizowania.";
        return report;
    }

    std::vector<GridCell> allCells;
    allCells.reserve(gridMap.size());

    for (auto& [key, cell] : gridMap) {
        cell.hasTop    = isSolidAt(gridMap, cell.gridX, cell.gridY + 1);
        cell.hasBottom = isSolidAt(gridMap, cell.gridX, cell.gridY - 1);
        cell.hasLeft   = isSolidAt(gridMap, cell.gridX - 1, cell.gridY);
        cell.hasRight  = isSolidAt(gridMap, cell.gridX + 1, cell.gridY);

        int h = cell.isSolid ? 1 : 0;
        int checkY = cell.gridY - 1;
        while (checkY >= minY - 10) {
            if (isSolidAt(gridMap, cell.gridX, checkY)) {
                h++;
                checkY--;
            } else {
                break;
            }
        }
        cell.structureHeight = h;

        int emptyAbove = 0;
        for (int y = cell.gridY + 1; y <= maxY + 8; ++y) {
            if (isSolidAt(gridMap, cell.gridX, y)) {
                break;
            }
            emptyAbove++;
        }
        cell.emptySpaceAbove = emptyAbove;
        allCells.push_back(cell);
    }

    // 2. ANALIZA GEOMETRII
    std::vector<GeometryGroup> groups;
    int nextGroupId = 0;

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            auto it = gridMap.find(packKey(x, y));
            if (it == gridMap.end() || !it->second.isSolid) continue;

            GridCell& cell = it->second;
            if (cell.groupId != -1) continue;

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

            if (!cell.hasTop &&
                isSolidAt(gridMap, x + 1, y + 1) &&
                isSolidAt(gridMap, x + 2, y + 2)) {
                GeometryGroup grp;
                grp.id = nextGroupId++;
                grp.type = GeometryType::StairsUp;
                grp.startX = x;
                grp.startY = y;
                int cx = x, cy = y;
                while (isSolidAt(gridMap, cx, cy)) {
                    auto& stepCell = gridMap[packKey(cx, cy)];
                    if (stepCell.groupId != -1) break;
                    stepCell.geometry = GeometryType::StairsUp;
                    stepCell.groupId = grp.id;
                    grp.cells.push_back({cx, cy});
                    cx += 1;
                    cy += 1;
                }
                groups.push_back(std::move(grp));
                continue;
            }

            if (!cell.hasTop &&
                isSolidAt(gridMap, x + 1, y - 1) &&
                isSolidAt(gridMap, x + 2, y - 2)) {
                GeometryGroup grp;
                grp.id = nextGroupId++;
                grp.type = GeometryType::StairsDown;
                grp.startX = x;
                grp.startY = y;
                int cx = x, cy = y;
                while (isSolidAt(gridMap, cx, cy)) {
                    auto& stepCell = gridMap[packKey(cx, cy)];
                    if (stepCell.groupId != -1) break;
                    stepCell.geometry = GeometryType::StairsDown;
                    stepCell.groupId = grp.id;
                    grp.cells.push_back({cx, cy});
                    cx += 1;
                    cy -= 1;
                }
                groups.push_back(std::move(grp));
                continue;
            }

            auto right1 = gridMap.find(packKey(x + 1, y));
            auto right2 = gridMap.find(packKey(x + 2, y));
            if (!cell.hasTop &&
                right1 != gridMap.end() && right1->second.isSolid && !right1->second.hasTop &&
                right2 != gridMap.end() && right2->second.isSolid && !right2->second.hasTop) {
                GeometryGroup grp;
                grp.id = nextGroupId++;
                grp.type = GeometryType::FlatSurface;
                grp.startX = x;
                grp.startY = y;
                int cx = x;
                while (true) {
                    auto flatIt = gridMap.find(packKey(cx, y));
                    if (flatIt == gridMap.end() || !flatIt->second.isSolid || flatIt->second.hasTop || flatIt->second.groupId != -1) {
                        break;
                    }
                    flatIt->second.geometry = GeometryType::FlatSurface;
                    flatIt->second.groupId = grp.id;
                    grp.cells.push_back({cx, y});
                    cx += 1;
                }
                groups.push_back(std::move(grp));
                continue;
            }
        }
    }

    report.detectedGroups = static_cast<int>(groups.size());

    // 3. ROZPOZNAWANIE STYLU
    StyleScores styleScores = evaluateStyle(allCells, groups);
    DecoStyle activeStyle = styleScores.detected;
    if (!opt.presetOverride.empty()) {
        activeStyle = styleFromPresetName(opt.presetOverride);
    } else if (!opt.preset.empty()) {
        activeStyle = styleFromPresetName(opt.preset);
    }
    report.styleName = styleToString(activeStyle);

    // 4. INTELIGENTNE DEKOROWANIE
    std::vector<DecoPlanItem> plan = planDecorations(groups, activeStyle, limit, opt.density, opt.seed);
    report.plannedObjects = static_cast<int>(plan.size());

    // 5. KONTROLA LICZBY OBIEKTÓW
    int objectsBefore = static_cast<int>(editor->m_objects->count());
    int actuallyAdded = 0;
    PlacedRecord record;
    record.objects.reserve(plan.size());

    for (const auto& item : plan) {
        int currentCount = static_cast<int>(editor->m_objects->count());
        if (currentCount >= MAX_SAFE_OBJECTS) {
            log::warn("[GryzoAutoDecoMod] Osiagnieto bezpieczny limit obiektow ({}).", MAX_SAFE_OBJECTS);
            break;
        }

        auto* newObj = editor->createObject(item.objectID, ccp(item.x, item.y), false);
        if (newObj) {
            newObj->setScale(item.scale);
            newObj->setRotation(item.rotation);
            newObj->setZOrder(item.zOrder);
            record.objects.push_back(newObj);
            actuallyAdded++;
        }
    }

    if (!record.objects.empty()) {
        g_history.push_back(std::move(record));
    }

    int objectsAfter = static_cast<int>(editor->m_objects->count());
    int realDelta = objectsAfter - objectsBefore;
    report.actuallyAddedObjects = realDelta;
    report.ok = true;
    report.message = fmt::format(
        "Styl: {} | Grupy: {} | Dodano: {}",
        report.styleName,
        report.detectedGroups,
        realDelta
    );

    log::info(
        "[GryzoAutoDecoMod] Styl: {} | Grupy: {} | Plan: {} | Faktycznie dodano: {} (licznik: {})",
        report.styleName,
        report.detectedGroups,
        report.plannedObjects,
        realDelta,
        actuallyAdded
    );

    return report;
}

RunResult AutoDecoGenerator::run(LevelEditorLayer* editor, int maxToAdd, bool selectedOnly) {
    RunResult report;
    if (!editor || !editor->m_objects) {
        report.ok = false;
        report.message = "Brak aktywnego LevelEditorLayer lub m_objects.";
        log::warn("[GryzoAutoDecoMod] Brak aktywnego LevelEditorLayer lub m_objects.");
        return report;
    }

    report.analyzedBlocks = static_cast<int>(editor->m_objects->count());
    report.ok = true;
    report.message = "Analiza gotowa.";
    (void)maxToAdd;
    (void)selectedOnly;
    return report;
}

} // namespace gryzo::deco
