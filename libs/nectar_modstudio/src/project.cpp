#include "nectar_modstudio/project.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <utility>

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

const char* propertyTypeName(PropertyType t)
{
    switch (t) {
    case PropertyType::Number: return "number";
    case PropertyType::Toggle: return "toggle";
    case PropertyType::Choice: return "choice";
    default: return "text";
    }
}
PropertyType parsePropertyType(const std::string& s)
{
    if (s == "number") return PropertyType::Number;
    if (s == "toggle") return PropertyType::Toggle;
    if (s == "choice") return PropertyType::Choice;
    return PropertyType::Text;
}
const char* triggerName(AttackTrigger t)
{
    switch (t) {
    case AttackTrigger::OnTouch: return "on_touch";
    case AttackTrigger::OnLowHealth: return "on_low_health";
    case AttackTrigger::OnTimer: return "on_timer";
    case AttackTrigger::Custom: return "custom";
    default: return "on_sight";
    }
}
AttackTrigger parseTrigger(const std::string& s)
{
    if (s == "on_touch") return AttackTrigger::OnTouch;
    if (s == "on_low_health") return AttackTrigger::OnLowHealth;
    if (s == "on_timer") return AttackTrigger::OnTimer;
    if (s == "custom") return AttackTrigger::Custom;
    return AttackTrigger::OnSight;
}
const char* actionName(AttackAction a)
{
    switch (a) {
    case AttackAction::Projectile: return "projectile";
    case AttackAction::AreaEffect: return "area_effect";
    case AttackAction::ApplyStatus: return "apply_status";
    case AttackAction::Summon: return "summon";
    case AttackAction::Custom: return "custom";
    default: return "contact_damage";
    }
}
AttackAction parseAction(const std::string& s)
{
    if (s == "projectile") return AttackAction::Projectile;
    if (s == "area_effect") return AttackAction::AreaEffect;
    if (s == "apply_status") return AttackAction::ApplyStatus;
    if (s == "summon") return AttackAction::Summon;
    if (s == "custom") return AttackAction::Custom;
    return AttackAction::ContactDamage;
}

Json toJson(const ModProject& p)
{
    Json j = {{"formatVersion",2},{"id",p.id},{"name",p.name},{"author",p.author}};
    j["pikmin"] = Json::array();
    for (const auto& v : p.pikmin)
        j["pikmin"].push_back({{"id",v.id},{"name",v.name},{"description",v.description},
            {"health",v.health},{"attack",v.attack},{"speed",v.speed},{"model",v.model},{"baseColor",v.baseColor}});

    j["hazards"] = Json::array();
    for (const auto& h : p.hazards) {
        Json v = {{"id",h.id},{"name",h.name},{"description",h.description},
            {"hazardType",h.hazardType},{"effect",h.effect},{"durationSeconds",h.durationSeconds},
            {"strength",h.strength},{"spreads",h.spreads}};
        v["properties"] = Json::array();
        for (const auto& prop : h.properties) {
            Json x = {{"key",prop.key},{"label",prop.label},{"type",propertyTypeName(prop.type)},
                {"value",prop.value},{"choices",prop.choices}};
            v["properties"].push_back(std::move(x));
        }
        j["hazards"].push_back(std::move(v));
    }

    j["bulborbs"] = Json::array();
    for (const auto& b : p.bulborbs) {
        Json v = {{"id",b.id},{"name",b.name},{"description",b.description},
            {"health",b.health},{"damage",b.damage},{"speed",b.speed},{"model",b.model}};
        v["attacks"] = Json::array();
        for (const auto& a : b.attacks)
            v["attacks"].push_back({{"id",a.id},{"name",a.name},{"trigger",triggerName(a.trigger)},
                {"action",actionName(a.action)},{"damage",a.damage},{"range",a.range},
                {"cooldownSeconds",a.cooldownSeconds},{"effect",a.effect},
                {"projectile",a.projectile},{"animation",a.animation}});
        v["animations"] = Json::array();
        for (const auto& clip : b.animations) {
            Json c = {{"id",clip.id},{"name",clip.name},{"durationSeconds",clip.durationSeconds},{"loop",clip.loop}};
            c["keyframes"] = Json::array();
            for (const auto& frame : clip.keyframes)
                c["keyframes"].push_back({{"timeSeconds",frame.timeSeconds},{"pose",frame.pose},
                    {"moveX",frame.moveX},{"moveY",frame.moveY},{"moveZ",frame.moveZ},
                    {"bodyAngle",frame.bodyAngle},{"headAngle",frame.headAngle},
                    {"leftArmAngle",frame.leftArmAngle},{"rightArmAngle",frame.rightArmAngle},
                    {"leftLegAngle",frame.leftLegAngle},{"rightLegAngle",frame.rightLegAngle}});
            v["animations"].push_back(std::move(c));
        }
        j["bulborbs"].push_back(std::move(v));
    }

    j["maps"] = Json::array();
    for (const auto& map : p.maps) {
        Json v = {{"id",map.id},{"name",map.name},{"width",map.width},{"height",map.height},{"tiles",map.tiles}};
        v["objects"] = Json::array();
        for (const auto& object : map.objects)
            v["objects"].push_back({{"id",object.id},{"kind",object.kind},{"assetId",object.assetId},{"x",object.x},{"y",object.y}});
        j["maps"].push_back(std::move(v));
    }

    j["blocks"] = Json::array();
    for (const auto& r : p.hazardRules) {
        Json conditions = Json::array({
            {{"block","pikmin.type_is"},{"value",r.pikminType}},
            {{"block","hazard.type_is"},{"value",r.hazardType}}
        });
        if (!r.hazardEffect.empty())
            conditions.push_back({{"block","hazard.effect_is"},{"value",r.hazardEffect}});
        if (!r.hazardPropertyKey.empty())
            conditions.push_back({{"block","hazard.property_is"},{"key",r.hazardPropertyKey},{"value",r.hazardPropertyValue}});
        j["blocks"].push_back({{"when",conditions},
            {"then",{{"block",r.ignoreDamage ? "hazard.ignore_damage" : "hazard.damage_multiplier"},
                     {"value",r.damageMultiplier}}}});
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
        out.formatVersion = get(j,"formatVersion",1);
        out.id = get(j,"id",std::string());
        out.name = get(j,"name",std::string("New Pikmin Mod"));
        out.author = get(j,"author",std::string());

        if (j.contains("pikmin") && j["pikmin"].is_array()) for (const auto& v : j["pikmin"]) {
            if (!v.is_object()) continue;
            out.pikmin.push_back({get(v,"id",std::string()),get(v,"name",std::string()),
                get(v,"description",std::string()),get(v,"health",100),get(v,"attack",10),
                get(v,"speed",1.0f),get(v,"model",std::string())});
        }
        if (j.contains("hazards") && j["hazards"].is_array()) for (const auto& v : j["hazards"]) {
            if (!v.is_object()) continue;
            HazardDefinition h;
            h.id=get(v,"id",std::string()); h.name=get(v,"name",std::string());
            h.description=get(v,"description",std::string()); h.hazardType=get(v,"hazardType",std::string());
            h.effect=get(v,"effect",std::string()); h.durationSeconds=get(v,"durationSeconds",0.0f);
            h.strength=get(v,"strength",1.0f); h.spreads=get(v,"spreads",false);
            if (v.contains("properties") && v["properties"].is_array()) for (const auto& x : v["properties"]) {
                if (!x.is_object()) continue;
                HazardProperty prop;
                prop.key=get(x,"key",std::string()); prop.label=get(x,"label",std::string());
                prop.type=parsePropertyType(get(x,"type",std::string("text")));
                prop.value=get(x,"value",std::string());
                if (x.contains("choices") && x["choices"].is_array())
                    prop.choices=x["choices"].get<std::vector<std::string>>();
                h.properties.push_back(std::move(prop));
            }
            out.hazards.push_back(std::move(h));
        }
        if (j.contains("bulborbs") && j["bulborbs"].is_array()) for (const auto& v : j["bulborbs"]) {
            if (!v.is_object()) continue;
            BulborbDefinition b;
            b.id=get(v,"id",std::string()); b.name=get(v,"name",std::string());
            b.description=get(v,"description",std::string()); b.health=get(v,"health",100);
            b.damage=get(v,"damage",10); b.speed=get(v,"speed",1.0f); b.model=get(v,"model",std::string());
            if (v.contains("attacks") && v["attacks"].is_array()) for (const auto& x : v["attacks"]) {
                if (!x.is_object()) continue;
                AttackDefinition a;
                a.id=get(x,"id",std::string()); a.name=get(x,"name",std::string());
                a.trigger=parseTrigger(get(x,"trigger",std::string("on_sight")));
                a.action=parseAction(get(x,"action",std::string("contact_damage")));
                a.damage=get(x,"damage",10.0f); a.range=get(x,"range",1.0f);
                a.cooldownSeconds=get(x,"cooldownSeconds",1.0f); a.effect=get(x,"effect",std::string());
                a.projectile=get(x,"projectile",std::string()); a.animation=get(x,"animation",std::string());
                b.attacks.push_back(std::move(a));
            }
            if (v.contains("animations") && v["animations"].is_array()) for (const auto& x : v["animations"]) {
                if (!x.is_object()) continue;
                AnimationClip clip;
                clip.id=get(x,"id",std::string()); clip.name=get(x,"name",std::string());
                clip.durationSeconds=get(x,"durationSeconds",1.0f); clip.loop=get(x,"loop",false);
                if (x.contains("keyframes") && x["keyframes"].is_array()) for (const auto& k : x["keyframes"]) {
                    if (!k.is_object()) continue;
                    clip.keyframes.push_back({get(k,"timeSeconds",0.0f),get(k,"pose",std::string()),
                        get(k,"moveX",0.0f),get(k,"moveY",0.0f),get(k,"moveZ",0.0f),
                        get(k,"bodyAngle",0.0f),get(k,"headAngle",0.0f),
                        get(k,"leftArmAngle",0.0f),get(k,"rightArmAngle",0.0f),
                        get(k,"leftLegAngle",0.0f),get(k,"rightLegAngle",0.0f)});
                }
                b.animations.push_back(std::move(clip));
            }
            out.bulborbs.push_back(std::move(b));
        }
        if (j.contains("maps") && j["maps"].is_array()) for (const auto& v : j["maps"]) {
            if (!v.is_object()) continue;
            MapDefinition map;
            map.id=get(v,"id",std::string()); map.name=get(v,"name",std::string());
            map.width=get(v,"width",12); map.height=get(v,"height",8);
            if (v.contains("tiles") && v["tiles"].is_array()) map.tiles=v["tiles"].get<std::vector<int>>();
            if (v.contains("objects") && v["objects"].is_array()) for (const auto& x : v["objects"]) {
                if (!x.is_object()) continue;
                map.objects.push_back({get(x,"id",std::string()),get(x,"kind",std::string()),
                    get(x,"assetId",std::string()),get(x,"x",0),get(x,"y",0)});
            }
            out.maps.push_back(std::move(map));
        }
        if (j.contains("blocks") && j["blocks"].is_array()) for (const auto& v : j["blocks"]) {
            if (!v.is_object() || !v.contains("when") || !v["when"].is_array() ||
                !v.contains("then") || !v["then"].is_object()) continue;
            HazardRule rule;
            for (const auto& condition : v["when"]) {
                if (!condition.is_object()) continue;
                const std::string block=get(condition,"block",std::string());
                const std::string value=get(condition,"value",std::string());
                if (block=="pikmin.type_is") rule.pikminType=value;
                if (block=="hazard.type_is") rule.hazardType=value;
                if (block=="hazard.effect_is") rule.hazardEffect=value;
                if (block=="hazard.property_is") {
                    rule.hazardPropertyKey=get(condition,"key",std::string());
                    rule.hazardPropertyValue=value;
                }
            }
            const auto& action=v["then"];
            const std::string block=get(action,"block",std::string());
            rule.ignoreDamage=block=="hazard.ignore_damage";
            rule.damageMultiplier=get(action,"value",1.0f);
            out.hazardRules.push_back(std::move(rule));
        }
        return true;
    } catch (const std::exception& e) {
        error=std::string("Invalid mod project JSON: ")+e.what();
        return false;
    }
}

std::string writeProject(const ModProject& project, std::string& error)
{
    try { return toJson(project).dump(2)+"\n"; }
    catch (const std::exception& e) { error=e.what(); return {}; }
}

std::vector<ValidationIssue> validateProject(const ModProject& p)
{
    std::vector<ValidationIssue> issues;
    if (p.formatVersion != 1 && p.formatVersion != 2)
        issues.push_back({true,"Unsupported mod project format version."});
    if (!validId(p.id)) issues.push_back({true,"Mod ID must use lowercase letters, numbers, '-' or '_'."});
    if (p.name.empty()) issues.push_back({true,"Give the mod a name."});

    std::set<std::string> pikminIds, pikminColors, hazardIds, hazardTypes, bulborbIds, mapIds;
    for (const auto& v:p.pikmin) {
        if (!validId(v.id)||!pikminIds.insert(v.id).second) issues.push_back({true,"Pikmin IDs must be valid and unique: "+v.id});
        if (v.name.empty()||v.health<1||v.attack<0||!std::isfinite(v.speed)||v.speed<=0||
            (v.baseColor!="red"&&v.baseColor!="blue"&&v.baseColor!="yellow"))
            issues.push_back({true,"Pikmin definition has invalid name or stats: "+v.id});
    }
    for (const auto& h:p.hazards) {
        if (!validId(h.id)||!hazardIds.insert(h.id).second) issues.push_back({true,"Hazard IDs must be valid and unique: "+h.id});
        if (h.name.empty()) issues.push_back({true,"Hazard needs a display name: "+h.id});
        if (!h.hazardType.empty()) hazardTypes.insert(h.hazardType);
        if (!std::isfinite(h.durationSeconds)||h.durationSeconds<0||!std::isfinite(h.strength)||h.strength<0)
            issues.push_back({true,"Hazard duration and strength must be non-negative: "+h.id});
        std::set<std::string> propertyKeys;
        for (const auto& prop:h.properties) {
            if (!validId(prop.key)||!propertyKeys.insert(prop.key).second)
                issues.push_back({true,"Hazard property keys must be valid and unique: "+h.id});
            if (prop.label.empty()) issues.push_back({true,"Hazard properties need a label: "+prop.key});
            if (prop.type==PropertyType::Choice) {
                if(prop.choices.empty()) issues.push_back({true,"Choice properties need at least one option: "+prop.key});
                else if(std::find(prop.choices.begin(),prop.choices.end(),prop.value)==prop.choices.end())
                    issues.push_back({true,"Choice property default must be one of its options: "+prop.key});
            } else if(prop.type==PropertyType::Toggle) {
                if(prop.value!="true"&&prop.value!="false")
                    issues.push_back({true,"Toggle property values must be true or false: "+prop.key});
            } else if(prop.type==PropertyType::Number) {
                char* end=nullptr;
                const float number=std::strtof(prop.value.c_str(),&end);
                if(end==prop.value.c_str()||!end||*end!='\\0'||!std::isfinite(number))
                    issues.push_back({true,"Number properties need a valid numeric value: "+prop.key});
            }
        }
    }
    for (const auto& b:p.bulborbs) {
        if (!validId(b.id)||!bulborbIds.insert(b.id).second) issues.push_back({true,"Bulborb IDs must be valid and unique: "+b.id});
        if (b.name.empty()||b.health<1||b.damage<0||!std::isfinite(b.speed)||b.speed<=0)
            issues.push_back({true,"Bulborb definition has invalid name or stats: "+b.id});
        std::set<std::string> attackIds, clipIds;
        for (const auto& a:b.attacks) {
            if (!validId(a.id)||!attackIds.insert(a.id).second) issues.push_back({true,"Attack IDs must be valid and unique: "+a.id});
            if (a.name.empty()||!std::isfinite(a.damage)||a.damage<0||!std::isfinite(a.range)||a.range<0||
                !std::isfinite(a.cooldownSeconds)||a.cooldownSeconds<0)
                issues.push_back({true,"Attack has invalid name, damage, range or cooldown: "+a.id});
        }
        for (const auto& clip:b.animations) {
            if (!validId(clip.id)||!clipIds.insert(clip.id).second) issues.push_back({true,"Animation IDs must be valid and unique: "+clip.id});
            if (clip.name.empty()||!std::isfinite(clip.durationSeconds)||clip.durationSeconds<=0)
                issues.push_back({true,"Animation needs a name and positive duration: "+clip.id});
            float previous=-1.0f;
            for (const auto& frame:clip.keyframes) {
                if (!std::isfinite(frame.timeSeconds)||frame.timeSeconds<previous||frame.timeSeconds>clip.durationSeconds)
                    issues.push_back({true,"Animation keyframes must be ordered and within the clip duration: "+clip.id});
                previous=frame.timeSeconds;
            }
        }
    }
    for (const auto& map:p.maps) {
        if (!validId(map.id)||!mapIds.insert(map.id).second) issues.push_back({true,"Map IDs must be valid and unique: "+map.id});
        if (map.name.empty()||map.width<4||map.width>64||map.height<4||map.height>64)
            issues.push_back({true,"Map needs a name and dimensions between 4 and 64: "+map.id});
        if (map.tiles.size()!=size_t(std::max(0,map.width)*std::max(0,map.height)))
            issues.push_back({true,"Map tile count does not match its dimensions: "+map.id});
        for (int tile : map.tiles) {
            if (tile < int(MapTile::Empty) || tile > int(MapTile::Spawn))
                issues.push_back({true,"Map contains an unknown tile type: "+map.id});
        }
        for (const auto& object:map.objects) {
            if (!validId(object.id)||object.x<0||object.y<0||object.x>=map.width||object.y>=map.height||
                (object.kind!="enemy"&&object.kind!="object"&&object.kind!="hazard"&&object.kind!="spawn"))
                issues.push_back({true,"Map object has an invalid ID, type or position: "+object.id});
        }
    }
    for (const auto& rule:p.hazardRules) {
        if (!pikminIds.count(rule.pikminType)) issues.push_back({true,"Block rule references an unknown Pikmin type: "+rule.pikminType});
        if (!hazardTypes.count(rule.hazardType)) issues.push_back({true,"Block rule references an unknown hazard type: "+rule.hazardType});
        if (!rule.hazardPropertyKey.empty()) {
            bool propertyFound=false;
            for (const auto& hazard:p.hazards) if (hazard.hazardType==rule.hazardType)
                for (const auto& property:hazard.properties) if (property.key==rule.hazardPropertyKey) propertyFound=true;
            if (!propertyFound) issues.push_back({true,"Block rule references an unknown hazard property: "+rule.hazardPropertyKey});
        }
        if (!std::isfinite(rule.damageMultiplier)||rule.damageMultiplier<0||rule.damageMultiplier>100)
            issues.push_back({true,"Hazard damage multiplier must be between 0 and 100."});
    }
    return issues;
}

float hazardDamageMultiplier(const ModProject& p,const std::string& pikminType,
                             const std::string& hazardType,const std::string& hazardEffect,
                             const std::string& hazardPropertyKey,const std::string& hazardPropertyValue)
{
    for (const auto& r:p.hazardRules) {
        if (r.pikminType!=pikminType||r.hazardType!=hazardType) continue;
        if (!r.hazardEffect.empty()&&r.hazardEffect!=hazardEffect) continue;
        if (!r.hazardPropertyKey.empty()&&
            (r.hazardPropertyKey!=hazardPropertyKey||r.hazardPropertyValue!=hazardPropertyValue)) continue;
        return r.ignoreDamage?0.0f:r.damageMultiplier;
    }
    return 1.0f;
}

bool shouldTriggerAttack(const AttackDefinition& attack,const AttackContext& context)
{
    switch(attack.trigger) {
    case AttackTrigger::OnSight: return context.targetVisible;
    case AttackTrigger::OnTouch: return context.targetTouching;
    case AttackTrigger::OnLowHealth: return context.ownerHealthFraction<=0.25f;
    case AttackTrigger::OnTimer: return context.elapsedSeconds>=std::max(0.0f,attack.cooldownSeconds);
    case AttackTrigger::Custom: return context.customTrigger;
    }
    return false;
}

AnimationSample sampleAnimation(const AnimationClip& clip,float timeSeconds)
{
    AnimationSample result;
    if(clip.keyframes.empty()) return result;
    const float duration=std::max(0.001f,clip.durationSeconds);
    float t=std::clamp(timeSeconds,0.0f,duration);
    if(clip.loop) t=std::fmod(std::max(0.0f,timeSeconds),duration);
    const AnimationKeyframe* before=&clip.keyframes.front();
    const AnimationKeyframe* after=before;
    for(const auto& frame:clip.keyframes) {
        if(frame.timeSeconds<=t) before=&frame;
        if(frame.timeSeconds>=t) {after=&frame;break;}
        after=&frame;
    }
    const float span=after->timeSeconds-before->timeSeconds;
    const float alpha=span>0.0001f?std::clamp((t-before->timeSeconds)/span,0.0f,1.0f):0.0f;
    result.pose=alpha<0.5f?before->pose:after->pose;
    result.moveX=before->moveX+(after->moveX-before->moveX)*alpha;
    result.moveY=before->moveY+(after->moveY-before->moveY)*alpha;
    result.moveZ=before->moveZ+(after->moveZ-before->moveZ)*alpha;
    result.bodyAngle=before->bodyAngle+(after->bodyAngle-before->bodyAngle)*alpha;
    result.headAngle=before->headAngle+(after->headAngle-before->headAngle)*alpha;
    result.leftArmAngle=before->leftArmAngle+(after->leftArmAngle-before->leftArmAngle)*alpha;
    result.rightArmAngle=before->rightArmAngle+(after->rightArmAngle-before->rightArmAngle)*alpha;
    result.leftLegAngle=before->leftLegAngle+(after->leftLegAngle-before->leftLegAngle)*alpha;
    result.rightLegAngle=before->rightLegAngle+(after->rightLegAngle-before->rightLegAngle)*alpha;
    return result;
}
} // namespace nectar::modstudio
