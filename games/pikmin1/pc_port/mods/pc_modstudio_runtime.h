#pragma once

class Piki;
namespace nectar::modstudio { struct PikminDefinition; }

/// Applies declarative Mod Studio hazard effects for the selected custom VS map.
void pc_modstudio_runtime_tick(Piki* piki);
const nectar::modstudio::PikminDefinition* pc_modstudio_pikmin_definition(const Piki* piki);
void pc_modstudio_apply_pikmin_stats(Piki* piki);
