#pragma once

#include <string>
#include <vector>

namespace nectar::modstudio {

// Data-first mod format. The UI edits these same records; the game runtime
// evaluates hazard rules without executing user-supplied native code.
struct PikminDefinition {
    std::string id;
    std::string name;
    std::string description;
    int health = 100;
    int attack = 10;
    float speed = 1.0f;
    std::string model;
};

struct HazardDefinition {
    std::string id;
    std::string name;
    std::string description;
};

struct BulborbDefinition {
    std::string id;
    std::string name;
    std::string description;
    int health = 100;
    int damage = 10;
    float speed = 1.0f;
    std::string model;
};

// A visual block rule currently supports:
// IF Pikmin Type is <pikminType>
// AND Hazard Type is <hazardType>
// THEN Ignore Damage
struct HazardRule {
    std::string pikminType;
    std::string hazardType;
    bool ignoreDamage = true;
    float damageMultiplier = 1.0f;
};

struct ModProject {
    int formatVersion = 1;
    std::string id;
    std::string name = "New Pikmin Mod";
    std::string author;
    std::vector<PikminDefinition> pikmin;
    std::vector<HazardDefinition> hazards;
    std::vector<BulborbDefinition> bulborbs;
    std::vector<HazardRule> hazardRules;
};

struct ValidationIssue {
    bool error = true;
    std::string message;
};

// Parse and serialize a project JSON document. No filesystem or game globals.
bool parseProject(const std::string& json, ModProject& out, std::string& error);
std::string writeProject(const ModProject& project, std::string& error);
std::vector<ValidationIssue> validateProject(const ModProject& project);

// Returns the multiplier to apply to hazard damage. A matching ignore-damage
// block returns 0; otherwise the matching rule's multiplier or 1 is returned.
float hazardDamageMultiplier(const ModProject& project, const std::string& pikminType,
                             const std::string& hazardType);

} // namespace nectar::modstudio
