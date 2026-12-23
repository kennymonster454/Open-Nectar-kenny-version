#pragma once

#include "nectar_modstudio/project.h"

class Piki;
struct BTeki;

/// Applies declarative Mod Studio hazard effects for the selected custom VS map.
void pc_modstudio_runtime_tick(Piki* piki);
const nectar::modstudio::PikminDefinition* pc_modstudio_pikmin_definition(const Piki* piki);
void pc_modstudio_apply_pikmin_stats(Piki* piki);
void pc_modstudio_runtime_tick_teki(BTeki* teki);
void pc_modstudio_runtime_forget_piki(Piki* piki);
void pc_modstudio_runtime_forget_teki(BTeki* teki);
