#pragma once

#include <string>
#include <vector>

namespace nectar::modstudio {

// Definitions are editable by the in-app touch UI and serialized in a mod
// project. The game must interpret these declarative actions; mod files never
// contain executable native code.
struct PikminDefinition {
    std::string id;
    std::string name;
    std::string description;
    int health = 100;
    int attack = 10;
    float speed = 1.0f;
    std::string model;
    std::string baseColor = "red"; // which built-in slot this custom type replaces
};

enum class PropertyType { Text, Number, Toggle, Choice };
struct HazardProperty {
    std::string key;       // stable key exposed to the block palette
    std::string label;     // human-readable editor label
    PropertyType type = PropertyType::Text;
    std::string value;
    std::vector<std::string> choices;
};

struct HazardDefinition {
    std::string id;
    std::string name;
    std::string description;
    std::string hazardType; // e.g. FUNGI; exposed as hazard.type_is
    std::string effect;     // e.g. POISON; exposed as hazard.effect_is
    float durationSeconds = 0.0f;
    float strength = 1.0f;
    bool spreads = false;
    std::vector<HazardProperty> properties;
};

enum class AttackTrigger { OnSight, OnTouch, OnLowHealth, OnTimer, Custom };
enum class AttackAction { ContactDamage, Projectile, AreaEffect, ApplyStatus, Summon, Custom };
struct AttackDefinition {
    std::string id;
    std::string name;
    AttackTrigger trigger = AttackTrigger::OnSight;
    AttackAction action = AttackAction::ContactDamage;
    float damage = 10.0f;
    float range = 1.0f;
    float cooldownSeconds = 1.0f;
    std::string effect;       // status/effect identifier for block rules
    std::string projectile;   // optional projectile identifier
    std::string animation;    // animation clip played while attacking
};

struct AnimationKeyframe {
    float timeSeconds = 0.0f;
    std::string pose;         // pose/model asset identifier
    float moveX = 0.0f;
    float moveY = 0.0f;
    float moveZ = 0.0f;
    float bodyAngle = 0.0f;
    float headAngle = 0.0f;
    float leftArmAngle = 0.0f;
    float rightArmAngle = 0.0f;
    float leftLegAngle = 0.0f;
    float rightLegAngle = 0.0f;
};
struct AnimationClip {
    std::string id;
    std::string name;
    float durationSeconds = 1.0f;
    bool loop = false;
    std::vector<AnimationKeyframe> keyframes;
};

struct BulborbDefinition {
    std::string id;
    std::string name;
    std::string description;
    int health = 100;
    int damage = 10;
    float speed = 1.0f;
    std::string model;
    std::vector<AttackDefinition> attacks;
    std::vector<AnimationClip> animations;
};

// Visual block rule: IF Pikmin Type is X AND Hazard Type is Y THEN ...
enum class MapTile : int { Empty = 0, Floor = 1, Wall = 2, Water = 3, Hazard = 4, Spawn = 5 };

struct MapObjectDefinition {
    std::string id;
    std::string kind;    // enemy, object, hazard, or spawn
    std::string assetId; // referenced mod entity or object identifier
    int x = 0;
    int y = 0;
};

struct MapDefinition {
    std::string id;
    std::string name;
    int width = 12;
    int height = 8;
    std::vector<int> tiles; // row-major MapTile values
    std::vector<MapObjectDefinition> objects;
};

// Visual block rule: IF Pikmin Type is X AND Hazard Type is Y THEN ...
struct HazardRule {
    std::string pikminType;
    std::string hazardType;
    std::string hazardEffect; // optional condition, e.g. FUNGI's POISON effect
    std::string hazardPropertyKey;
    std::string hazardPropertyValue;
    bool ignoreDamage = true;
    float damageMultiplier = 1.0f;
};

struct ModProject {
    int formatVersion = 2;
    std::string id;
    std::string name = "New Pikmin Mod";
    std::string author;
    std::vector<PikminDefinition> pikmin;
    std::vector<HazardDefinition> hazards;
    std::vector<BulborbDefinition> bulborbs;
    std::vector<MapDefinition> maps;
    std::vector<HazardRule> hazardRules;
};

struct ValidationIssue {
    bool error = true;
    std::string message;
};

bool parseProject(const std::string& json, ModProject& out, std::string& error);
std::string writeProject(const ModProject& project, std::string& error);
std::vector<ValidationIssue> validateProject(const ModProject& project);

struct AttackContext {
    bool targetVisible = false;
    bool targetTouching = false;
    float ownerHealthFraction = 1.0f;
    float elapsedSeconds = 0.0f;
    bool customTrigger = false;
};

// Evaluates the visual block rule and the attack trigger without executing
// native code. The game runtime can consume these results safely.
float hazardDamageMultiplier(const ModProject& project, const std::string& pikminType,
                             const std::string& hazardType, const std::string& hazardEffect = {},
                             const std::string& hazardPropertyKey = {},
                             const std::string& hazardPropertyValue = {});
bool shouldTriggerAttack(const AttackDefinition& attack, const AttackContext& context);
struct AnimationSample {
    std::string pose;
    float moveX = 0.0f, moveY = 0.0f, moveZ = 0.0f;
    float bodyAngle = 0.0f, headAngle = 0.0f;
    float leftArmAngle = 0.0f, rightArmAngle = 0.0f;
    float leftLegAngle = 0.0f, rightLegAngle = 0.0f;
};
AnimationSample sampleAnimation(const AnimationClip& clip, float timeSeconds);

} // namespace nectar::modstudio
