#ifndef GRYZO_AUTODECOMOD_GENERATOR_HPP
#define GRYZO_AUTODECOMOD_GENERATOR_HPP

#pragma once

#include <vector>
#include <string>
#include <utility>
#include <cstdint>

class LevelEditorLayer;

namespace gryzo::deco {

constexpr float GRID_SIZE = 30.0f;
constexpr float HALF_GRID = 15.0f;
constexpr int MAX_SAFE_OBJECTS = 39000;

enum class Kind {
    Solid,
    Partial,
    Blocked,
    Decoration
};

struct LayoutObject {
    float x = 0.0f;
    float y = 0.0f;
    int objectID = 0;
    Kind kind = Kind::Solid;
    bool selected = false;
};

struct Options {
    int maxToAdd = 1500;
    int maxObjects = 1500;
    bool selectedOnly = false;
    std::string preset;
    std::string presetOverride;

    int presetIndex = 0;
    float density = 0.6f;
    uint32_t seed = 0;
    int baseChannel = 1;
    bool recolorLayout = false;
    int editorLayer = 0;

    bool outlines = true;
    bool glow = true;
    bool topDecor = true;
    bool groundDecor = true;
    bool hangDecor = true;
    bool sideDecor = false;
    bool props = true;
    bool background = true;
    bool colors = true;
    bool replaceLast = true;
};

struct RunResult {
    int analyzedBlocks = 0;
    int detectedGroups = 0;
    int plannedObjects = 0;
    int actuallyAddedObjects = 0;
    std::string styleName = "Balanced";
    std::string message;
    bool ok = true;
};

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

using GenerationReport = RunResult;

uint64_t packKey(int x, int y);
int toGridX(float worldX);
int toGridY(float worldY);
float toWorldX(int gridX);
float toWorldY(int gridY);
bool isHazardID(int id);
bool isSolidBlockID(int id);
bool isDecoId(int id);
const char* styleToString(DecoStyle style);

RunResult decorateEditor(Options const& opt);
RunResult removeDeco(bool undoLast);

class AutoDecoGenerator {
public:
    RunResult run(LevelEditorLayer* editor, int maxToAdd = 1500, bool selectedOnly = false);
    RunResult runWithOptions(Options const& opt);

    StyleScores evaluateStyle(const std::vector<GridCell>& cells, const std::vector<GeometryGroup>& groups) const;
    std::vector<DecoPlanItem> planDecorations(
        const std::vector<GeometryGroup>& groups,
        DecoStyle style,
        int maxToAdd = 1500,
        float density = 0.6f,
        uint32_t seed = 0
    ) const;
};

} // namespace gryzo::deco

namespace autodeco = gryzo::deco;

#endif // GRYZO_AUTODECOMOD_GENERATOR_HPP
