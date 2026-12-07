#pragma once

#include "Generator.hpp"
#include "Presets.hpp"

#include <string>

namespace autodeco {

using Options = gryzo::deco::Options;
using RunResult = gryzo::deco::RunResult;   // albo zostaw własną wersję jeśli jest inna

// ... reszta deklaracji (decorateEditor, removeDeco, editorIsOpen itd.) zostaje

bool editorIsOpen();
bool hasUndoableRun();
RunResult decorateEditor(Options const& opt);
RunResult removeDeco(bool lastRunOnly);

}  // namespace autodeco
