#pragma once
using namespace autodeco;
#include "Generator.hpp"
#include "Presets.hpp"

#include <string>

namespace autodeco {

using Options = gryzo::deco::Options;
using RunResult = gryzo::deco::RunResult;

bool editorIsOpen();
bool hasUndoableRun();
RunResult decorateEditor(Options const& opt);
RunResult removeDeco(bool lastRunOnly);

}  // namespace autodeco

