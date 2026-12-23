#include "nectar_modstudio/project.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <nlohmann/json.hpp>

namespace nectar::modstudio {
namespace {

using Json = nlohmann::json;

template <typename T>
T get(const Json& j, const char* key, const T& fallback)
{
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) return fallback;
    try { return it->get<T>(); } catch (...) { return fallback; }
}

bool validId(const std::string& id)
{
    if (id.empty() || id.size() > 48) return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

Json toJson(const ModProject& p)
{
    Json j;
    j["formatVersion"] = p.formatVersion;
    j["id"] = p.id;
    j["name"] = p.name;
    j["author"] = p.author;
    j["pikmin"] = Json::array();
    for (const auto& v : p.pikmin) {
        j["pikmin"].push_back({{"id",v.id},{"name",v.name},{"description",v.description},
            {"health",v.health},{"attack",v.attack},{"speed",v.speed},{"model",v.model}});
    }
    j["hazards"] = Json::array();
    for (const auto& v : p.hazards)
        j["hazards"].push_back({{"id",v.id},{"name",v.name},{"description",v.description}});
    j["bulborbs"] = Json::array();
    for (const auto& v : p.bulborbs) {
        j["bulborbs"].push_back({{"id",v.id},{"name",v.name},{"description",v.description},
            {"health",v.health},{"damage",v.damage},{"speed",v.speed},{"model",v.model}});
    }
    j["blocks"] = Json::array();
    for (const auto& r : p.hazardRules) {
        j["blocks"].push_back({
            {"when", Json::array({
                {{"block","pikmin.type_is"},{"value",r.pikminType}},
                {{"block","hazard.type_is"},{"value",r.hazardType}}
            })},
            {"then", {{"block", r.ignoreDamage ? "hazard.ignore_damage" : "hazard.damage_multiplier"},
                       {"value", r.damageMultiplier}}}
        });
    }
    return j;
}

} // namespace

bool parseProject(const std::string& source, ModProject& out, std::string& error)
{
    try {
        const Json j = Json::parse(source);
        if (!j.is_object()) { error = "Project root must be an object."; return false; }
        out = ModProject{};
        out.formatVersion = get(j, "formatVersion", 1);
        out.id = get(j, "id", std::string());
        out.name = get(j, "name", std::string("New Pikmin Mod"));
        out.author = get(j, "author", std::string());

        if (j.contains("pikmin") && j["pikmin"].is_array()) for (const auto& v : j["pikmin"]) {
            if (!v.is_object()) continue;
            out.pikmin.push_back({get(v,"id",std::string()),get(v,"name",std::string()),
                get(v,"description",std::string()),get(v,"health",100),get(v,"attack",10),
                get(v,"speed",1.0f),get(v,"model",std::string())});
        }
        if (j.contains("hazards") && j["hazards"].is_array()) for (const auto& v : j["hazards"]) {
            if (!v.is_object()) continue;
            out.hazards.push_back({get(v,"id",std::string()),get(v,"name",std::string()),
                get(v,"description",std::string())});
        }
        if (j.contains("bulborbs") && j["bulborbs"].is_array()) for (const auto& v : j["bulborbs"]) {
            if (!v.is_object()) continue;
            out.bulborbs.push_back({get(v,"id",std::string()),get(v,"name",std::string()),
                get(v,"description",std::string()),get(v,"health",100),get(v,"damage",10),
                get(v,"speed",1.0f),get(v,"model",std::string())});
        }
        if (j.contains("blocks") && j["blocks"].is_array()) for (const auto& v : j["blocks"]) {
            if (!v.is_object() || !v.contains("when") || !v["when"].is_array() ||
                !v.contains("then") || !v["then"].is_object()) continue;
            HazardRule rule;
            for (const auto& condition : v["when"]) {
                if (!condition.is_object()) continue;
                const std::string block = get(condition,"block",std::string());
                const std::string value = get(condition,"value",std::string());
                if (block == "pikmin.type_is") rule.pikminType = value;
                if (block == "hazard.type_is") rule.hazardType = value;
            }
            const auto& action = v["then"];
            const std::string block = get(action,"block",std::string());
            rule.ignoreDamage = block == "hazard.ignore_damage";
            rule.damageMultiplier = get(action,"value",1.0f);
            out.hazardRules.push_back(std::move(rule));
        }
        return true;
    } catch (const std::exception& e) {
        error = std::string("Invalid mod project JSON: ") + e.what();
        return false;
    }
}

std::string writeProject(const ModProject& project, std::string& error)
{
    try { return toJson(project).dump(2) + "\n"; }
    catch (const std::exception& e) { error = e.what(); return {}; }
}

std::vector<ValidationIssue> validateProject(const ModProject& p)
{
    std::vector<ValidationIssue> issues;
    if (p.formatVersion != 1) issues.push_back({true,"Unsupported mod project format version."});
    if (!validId(p.id)) issues.push_back({true,"Mod ID must use lowercase letters, numbers, '-' or '_'."});
    if (p.name.empty()) issues.push_back({true,"Give the mod a name."});

    std::set<std::string> pikminIds, hazardIds, bulborbIds;
    for (const auto& v : p.pikmin) {
        if (!validId(v.id) || !pikminIds.insert(v.id).second) issues.push_back({true,"Pikmin IDs must be valid and unique: " + v.id});
        if (v.name.empty() || v.health < 1 || v.attack < 0 || !std::isfinite(v.speed) || v.speed <= 0)
            issues.push_back({true,"Pikmin definition has invalid name or stats: " + v.id});
    }
    for (const auto& v : p.hazards) {
        if (!validId(v.id) || !hazardIds.insert(v.id).second) issues.push_back({true,"Hazard IDs must be valid and unique: " + v.id});
        if (v.name.empty()) issues.push_back({true,"Hazard needs a display name: " + v.id});
    }
    for (const auto& v : p.bulborbs) {
        if (!validId(v.id) || !bulborbIds.insert(v.id).second) issues.push_back({true,"Bulborb IDs must be valid and unique: " + v.id});
        if (v.name.empty() || v.health < 1 || v.damage < 0 || !std::isfinite(v.speed) || v.speed <= 0)
            issues.push_back({true,"Bulborb definition has invalid name or stats: " + v.id});
    }
    for (const auto& r : p.hazardRules) {
        if (!pikminIds.count(r.pikminType)) issues.push_back({true,"Block rule references an unknown Pikmin type: " + r.pikminType});
        if (!hazardIds.count(r.hazardType)) issues.push_back({true,"Block rule references an unknown hazard: " + r.hazardType});
        if (!std::isfinite(r.damageMultiplier) || r.damageMultiplier < 0 || r.damageMultiplier > 100)
            issues.push_back({true,"Hazard damage multiplier must be between 0 and 100."});
    }
    return issues;
}

float hazardDamageMultiplier(const ModProject& p, const std::string& pikminType, const std::string& hazardType)
{
    for (const auto& r : p.hazardRules) {
        if (r.pikminType != pikminType || r.hazardType != hazardType) continue;
        return r.ignoreDamage ? 0.0f : r.damageMultiplier;
    }
    return 1.0f;
}

} // namespace nectar::modstudio
