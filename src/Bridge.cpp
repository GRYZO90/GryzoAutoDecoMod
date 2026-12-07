#include "Bridge.hpp"

#include <Geode/Geode.hpp>

#include <vector>

using namespace geode::prelude;

namespace autodeco {

namespace {

constexpr char const* kTag = "autodeco-run-id";

int g_runCounter = 0;
std::vector<int> g_runs;

int removeTagged(LevelEditorLayer* lel, int runId) {
    auto all = lel->getAllObjects();
    if (!all) return 0;

    std::vector<GameObject*> victims;
    for (unsigned i = 0; i < all->count(); ++i) {
        auto obj = static_cast<GameObject*>(all->objectAtIndex(i));
        if (!obj) continue;
        auto tag = static_cast<CCInteger*>(obj->getUserObject(kTag));
        if (!tag) continue;
        if (runId == 0 || tag->getValue() == runId) victims.push_back(obj);
    }

    if (victims.empty()) return 0;

    if (auto ui = lel->m_editorUI) ui->deselectAll();
    for (auto obj : victims) lel->removeObject(obj, true);
    lel->dirtifyTriggers();
    return static_cast<int>(victims.size());
}

}  // anonymous namespace

bool editorIsOpen() {
    auto lel = LevelEditorLayer::get();
    return lel && lel->m_editorUI;
}

bool hasUndoableRun() {
    return !g_runs.empty();
}

RunResult decorateEditor(Options const& opt) {
    auto lel = LevelEditorLayer::get();
    if (!lel || !lel->m_editorUI) {
        RunResult res;
        res.message = "Open the level editor first.";
        res.ok = false;
        return res;
    }

    if (opt.replaceLast && !g_runs.empty()) {
        removeTagged(lel, g_runs.back());
        g_runs.pop_back();
    }

    gryzo::deco::AutoDecoGenerator gen;
    auto result = gen.runWithOptions(opt);

    if (result.ok && result.actuallyAddedObjects > 0) {
        int runId = ++g_runCounter;
        g_runs.push_back(runId);
    }

    return result;
}

RunResult removeDeco(bool lastRunOnly) {
    RunResult res;
    auto lel = LevelEditorLayer::get();
    if (!lel || !lel->m_editorUI) {
        res.message = "Open the level editor first.";
        res.ok = false;
        return res;
    }

    if (lastRunOnly) {
        if (g_runs.empty()) {
            res.message = "Nothing to undo.";
            return res;
        }
        int removed = removeTagged(lel, g_runs.back());
        g_runs.pop_back();
        res.ok = removed > 0;
        res.message = res.ok ? fmt::format("Removed {} objects", removed) : "Nothing to remove.";
    } else {
        int removed = removeTagged(lel, 0);
        g_runs.clear();
        res.ok = removed > 0;
        res.message = res.ok ? fmt::format("Removed {} objects", removed) : "Nothing to remove.";
    }

    return res;
}

}  // namespace autodeco
