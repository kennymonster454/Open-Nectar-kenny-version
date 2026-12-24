#include "modstudio_ui.h"

#include "imgui.h"
#include "nectar_modstudio/project.h"
#include "nectar_mapcore/map.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <utility>

namespace pikmin::launcher {
namespace {
using namespace nectar::modstudio;

struct EditorState {
    ModProject project;
    std::string filePath;
    bool loaded = false;
    bool dirty = false;
    int page = 0;
    int selectedPikmin = -1;
    int selectedHazard = -1;
    int selectedBulborb = -1;
    int selectedRule = -1;
    int selectedAttack = -1;
    int selectedClip = -1;
    int selectedFrame = -1;
    char projectId[64] = "my_pikmin_mod";
    char projectName[128] = "New Pikmin Mod";
    char author[96] = "";
    char name[96] = "";
    char description[256] = "";
    char id[64] = "";
    char type[64] = "";
    char effect[64] = "";
    char propertyKey[64] = "";
    char propertyLabel[96] = "";
    char propertyValue[96] = "";
    char propertyChoices[192] = "default, alternate";
    int propertyType = int(PropertyType::Text);
    char attackName[96] = "";
    char attackEffect[96] = "";
    char attackProjectile[96] = "";
    char attackAnimation[96] = "";
    char clipName[96] = "";
    char model[256] = "";
    int mapTile = int(MapTile::Floor);
    int selectedMap = -1;
    bool previewPlaying = false;
    float previewTime = 0.0f;
    std::string dataDirectory;
    std::string exportMessage;
};

EditorState& editor() { static EditorState s; return s; }

void copyText(char* dst, std::size_t cap, const std::string& value)
{
    if (!cap) return;
    std::snprintf(dst, cap, "%s", value.c_str());
}

std::string makeId(const char* prefix, std::size_t n)
{
    return std::string(prefix) + "_" + std::to_string(n + 1);
}

void loadIfNeeded(EditorState& s, const std::string& dataDirectory)
{
    const std::string path = dataDirectory.empty()
        ? std::string("modstudio-project.json")
        : (std::filesystem::path(dataDirectory) / "modstudio" / "project.json").string();
    if (s.loaded && s.filePath == path) return;
    s.filePath = path;
    s.loaded = true;
    std::ifstream in(path, std::ios::binary);
    if (in) {
        const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string error;
        parseProject(json, s.project, error);
    }
    copyText(s.projectId, sizeof(s.projectId), s.project.id.empty() ? "my_pikmin_mod" : s.project.id);
    copyText(s.projectName, sizeof(s.projectName), s.project.name);
    copyText(s.author, sizeof(s.author), s.project.author);
}

bool saveProject(EditorState& s)
{
    s.project.id = s.projectId;
    s.project.name = s.projectName;
    s.project.author = s.author;
    const auto issues = validateProject(s.project);
    for (const auto& issue : issues) if (issue.error) return false;
    std::string error;
    const std::string json = writeProject(s.project, error);
    if (json.empty()) return false;
    std::error_code ec;
    const auto parent = std::filesystem::path(s.filePath).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (ec) return false;
    const std::string temp = s.filePath + ".tmp";
    { std::ofstream out(temp, std::ios::binary | std::ios::trunc); if (!out) return false; out << json; if (!out) return false; }
    std::filesystem::rename(temp, s.filePath, ec);
    if (ec) { std::filesystem::remove(s.filePath, ec); ec.clear(); std::filesystem::rename(temp, s.filePath, ec); }
    if (ec) return false;
    s.dirty = false;
    return true;
}

bool actionButton(const char* label, bool primary = false)
{
    const ImVec2 size(std::max(132.0f, ImGui::GetContentRegionAvail().x), 48.0f);
    if (primary) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.48f, 0.22f, 1.0f));
    const bool clicked = ImGui::Button(label, size);
    if (primary) ImGui::PopStyleColor();
    return clicked;
}

void section(const char* label)
{
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(1.0f, 0.68f, 0.22f, 1.0f), "%s", label);
    ImGui::Spacing();
}

void drawProject(EditorState& s)
{
    section("PROJECT");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("Project ID", s.projectId, sizeof(s.projectId))) s.dirty = true;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("Project name", s.projectName, sizeof(s.projectName))) s.dirty = true;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("Author", s.author, sizeof(s.author))) s.dirty = true;
}

void drawPikmin(EditorState& s)
{
    section("CUSTOM PIKMIN");
    ImGui::TextWrapped("The game currently has three Pikmin slots. Assign one custom type to each Red, Yellow or Blue slot; its health, attack and speed are applied in VS maps that contain this Mod Studio project.");
    if (actionButton("+ Create Pikmin", true)) {
        PikminDefinition p;
        p.id = makeId("pikmin", s.project.pikmin.size());
        p.name = "New Pikmin";
        s.project.pikmin.push_back(p);
        s.selectedPikmin = int(s.project.pikmin.size()) - 1;
        s.dirty = true;
    }
    for (int i = 0; i < int(s.project.pikmin.size()); ++i) {
        ImGui::PushID(i);
        if (ImGui::Selectable((s.project.pikmin[i].name + "  [" + s.project.pikmin[i].id + "]").c_str(),
                              s.selectedPikmin == i, 0, ImVec2(0, 42))) s.selectedPikmin = i;
        ImGui::PopID();
    }
    if (s.selectedPikmin >= 0 && s.selectedPikmin < int(s.project.pikmin.size())) {
        auto& p = s.project.pikmin[size_t(s.selectedPikmin)];
        copyText(s.name, sizeof(s.name), p.name);
        copyText(s.id, sizeof(s.id), p.id);
        section("SELECTED PIKMIN");
        if (ImGui::InputText("Name", s.name, sizeof(s.name))) { p.name = s.name; s.dirty = true; }
        if (ImGui::InputText("ID", s.id, sizeof(s.id))) { p.id = s.id; s.dirty = true; }
        if (ImGui::SliderInt("Health", &p.health, 1, 1000)) s.dirty = true;
        if (ImGui::SliderInt("Attack", &p.attack, 0, 500)) s.dirty = true;
        if (ImGui::SliderFloat("Speed", &p.speed, 0.1f, 5.0f, "%.1f")) s.dirty = true;
        copyText(s.model, sizeof(s.model), p.model);
        if (ImGui::InputText("Installed character pack ID", s.model, sizeof(s.model))) { p.model=s.model; s.dirty=true; }
        const char* baseColors[]={"Red","Yellow","Blue"};
        int baseColor=p.baseColor=="red"?0:(p.baseColor=="yellow"?1:2);
        if(ImGui::Combo("Replaces base color",&baseColor,baseColors,3)) {
            p.baseColor=baseColor==0?"red":(baseColor==1?"yellow":"blue");s.dirty=true;
        }
        if (actionButton("Delete selected Pikmin")) {
            s.project.pikmin.erase(s.project.pikmin.begin() + s.selectedPikmin);
            s.selectedPikmin = -1; s.dirty = true;
        }
    }
}

void drawHazards(EditorState& s)
{
    section("CUSTOM HAZARDS");
    if (actionButton("+ Create Hazard", true)) {
        HazardDefinition h;
        h.id = makeId("hazard", s.project.hazards.size());
        h.name = "New Hazard";
        h.hazardType = "CUSTOM";
        h.effect = "DAMAGE";
        s.project.hazards.push_back(h);
        s.selectedHazard = int(s.project.hazards.size()) - 1;
        s.dirty = true;
    }
    for (int i = 0; i < int(s.project.hazards.size()); ++i) {
        ImGui::PushID(1000 + i);
        if (ImGui::Selectable((s.project.hazards[i].name + "  [" + s.project.hazards[i].hazardType + "]").c_str(),
                              s.selectedHazard == i, 0, ImVec2(0, 42))) s.selectedHazard = i;
        ImGui::PopID();
    }
    if (s.selectedHazard >= 0 && s.selectedHazard < int(s.project.hazards.size())) {
        auto& h = s.project.hazards[size_t(s.selectedHazard)];
        copyText(s.name, sizeof(s.name), h.name); copyText(s.id, sizeof(s.id), h.id);
        copyText(s.type, sizeof(s.type), h.hazardType); copyText(s.effect, sizeof(s.effect), h.effect);
        section("HAZARD PROPERTIES");
        if (ImGui::InputText("Name", s.name, sizeof(s.name))) { h.name=s.name; s.dirty=true; }
        if (ImGui::InputText("ID", s.id, sizeof(s.id))) { h.id=s.id; s.dirty=true; }
        if (ImGui::InputText("Hazard type (block value)", s.type, sizeof(s.type))) { h.hazardType=s.type; s.dirty=true; }
        const char* hazardEffects[]={"FIRE","POISON","DAMAGE"};
        int effectIndex=h.effect=="FIRE"?0:(h.effect=="POISON"?1:2);
        if(ImGui::Combo("Hazard effect (block value)",&effectIndex,hazardEffects,3)) {
            h.effect=hazardEffects[effectIndex];copyText(s.effect,sizeof(s.effect),h.effect);s.dirty=true;
        }
        ImGui::TextWrapped("These effects run on custom VS maps. Your hazard type and properties are available to the IF/THEN block editor.");
        if (ImGui::SliderFloat("Duration (seconds)", &h.durationSeconds, 0.0f, 120.0f, "%.1f")) s.dirty=true;
        if (ImGui::SliderFloat("Strength", &h.strength, 0.0f, 10.0f, "%.1f")) s.dirty=true;
        if (ImGui::Checkbox("Spreads to nearby targets", &h.spreads)) s.dirty=true;
        section("CUSTOM PROPERTIES");
        if (ImGui::InputText("Property key", s.propertyKey, sizeof(s.propertyKey))) {}
        if (ImGui::InputText("Property label", s.propertyLabel, sizeof(s.propertyLabel))) {}
        const char* propertyTypes[]={"Text","Number","Toggle","Choice"};
        ImGui::Combo("Property type",&s.propertyType,propertyTypes,4);
        if(s.propertyType==int(PropertyType::Toggle)) {
            if(!s.propertyValue[0]) copyText(s.propertyValue,sizeof(s.propertyValue),"false");
            bool enabled=std::strcmp(s.propertyValue,"true")==0;
            if(ImGui::Checkbox("Default enabled",&enabled)) {copyText(s.propertyValue,sizeof(s.propertyValue),enabled?"true":"false");s.dirty=true;}
        } else {
            if (ImGui::InputText("Property value", s.propertyValue, sizeof(s.propertyValue))) {}
        }
        if(s.propertyType==int(PropertyType::Choice))
            ImGui::InputText("Choice options (comma separated)",s.propertyChoices,sizeof(s.propertyChoices));
        if (actionButton("+ Add property")) {
            HazardProperty p;
            p.key = s.propertyKey[0] ? s.propertyKey : makeId("property", h.properties.size());
            p.label = s.propertyLabel[0] ? s.propertyLabel : p.key;
            p.type = PropertyType(s.propertyType);
            p.value = s.propertyValue;
            if(p.type==PropertyType::Choice) {
                std::string options=s.propertyChoices;
                std::size_t begin=0;
                while(begin<=options.size()) {
                    const std::size_t end=options.find(',',begin);
                    std::string choice=options.substr(begin,end==std::string::npos?std::string::npos:end-begin);
                    const auto first=choice.find_first_not_of(" \t");
                    const auto last=choice.find_last_not_of(" \t");
                    if(first!=std::string::npos) p.choices.push_back(choice.substr(first,last-first+1));
                    if(end==std::string::npos) break;
                    begin=end+1;
                }
                if(p.choices.empty()) p.choices={"default","alternate"};
                p.value=p.choices.front();
            }
            h.properties.push_back(p);
            s.propertyKey[0]=s.propertyLabel[0]=s.propertyValue[0]='\0';
            s.propertyChoices[0]='\0';
            s.dirty=true;
        }
        for (std::size_t i=0;i<h.properties.size();++i) {
            ImGui::PushID(int(i)+2000);
            ImGui::Text("%s = %s",h.properties[i].key.c_str(),h.properties[i].value.c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) { h.properties.erase(h.properties.begin()+int(i)); s.dirty=true; }
            ImGui::PopID();
        }
        if (actionButton("Delete selected hazard")) {
            s.project.hazards.erase(s.project.hazards.begin()+s.selectedHazard);
            s.selectedHazard=-1; s.dirty=true;
        }
    }
}

void drawBlocks(EditorState& s)
{
    section("VISUAL HAZARD RULES");
    ImGui::TextWrapped("Rules use the types and effects you created in Hazard Maker. No manual code is needed.");
    if (actionButton("+ Add IF / THEN rule", true)) {
        HazardRule r;
        if (!s.project.pikmin.empty()) r.pikminType=s.project.pikmin.front().id;
        if (!s.project.hazards.empty()) {
            r.hazardType=s.project.hazards.front().hazardType;
            r.hazardEffect=s.project.hazards.front().effect;
        }
        s.project.hazardRules.push_back(r);
        s.selectedRule=int(s.project.hazardRules.size())-1; s.dirty=true;
    }
    for (int i=0;i<int(s.project.hazardRules.size());++i) {
        ImGui::PushID(3000+i);
        if (ImGui::Selectable(("IF Pikmin + "+s.project.hazardRules[i].hazardType+" THEN "+(s.project.hazardRules[i].ignoreDamage?"No damage":"Damage rule")).c_str(),
                              s.selectedRule==i,false,ImVec2(0,44))) s.selectedRule=i;
        ImGui::PopID();
    }
    if (s.selectedRule>=0&&s.selectedRule<int(s.project.hazardRules.size())) {
        auto& r=s.project.hazardRules[size_t(s.selectedRule)];
        if (s.project.pikmin.empty()||s.project.hazards.empty()) {
            ImGui::TextWrapped("Create at least one Pikmin type and one hazard first.");
        } else {
            std::vector<const char*> pikminNames, hazardNames, effectNames;
            for (const auto& p:s.project.pikmin) pikminNames.push_back(p.id.c_str());
            for (const auto& h:s.project.hazards) { hazardNames.push_back(h.hazardType.c_str()); effectNames.push_back(h.effect.c_str()); }
            int pi=0, hi=0, ei=0;
            for (int i=0;i<int(pikminNames.size());++i) if (r.pikminType==pikminNames[size_t(i)]) pi=i;
            for (int i=0;i<int(hazardNames.size());++i) if (r.hazardType==hazardNames[size_t(i)]) hi=i;
            for (int i=0;i<int(effectNames.size());++i) if (r.hazardEffect==effectNames[size_t(i)]) ei=i;
            if (ImGui::Combo("Pikmin type", &pi, pikminNames.data(), int(pikminNames.size()))) { r.pikminType=pikminNames[size_t(pi)]; s.dirty=true; }
            if (ImGui::Combo("Hazard type", &hi, hazardNames.data(), int(hazardNames.size()))) { r.hazardType=hazardNames[size_t(hi)]; s.dirty=true; }
            if (ImGui::Combo("Effect", &ei, effectNames.data(), int(effectNames.size()))) { r.hazardEffect=effectNames[size_t(ei)]; s.dirty=true; }
            const auto& selectedHazard=s.project.hazards[size_t(hi)];
            if(!selectedHazard.properties.empty()) {
                std::vector<const char*> propertyLabels;
                for(const auto& property:selectedHazard.properties) propertyLabels.push_back(property.label.c_str());
                if(r.hazardPropertyKey.empty()) {
                    r.hazardPropertyKey=selectedHazard.properties.front().key;
                    r.hazardPropertyValue=selectedHazard.properties.front().value;
                    s.dirty=true;
                }
                int propertyIndex=0;
                bool propertyMatched=false;
                for(int i=0;i<int(selectedHazard.properties.size());++i) {
                    if(selectedHazard.properties[size_t(i)].key==r.hazardPropertyKey) {propertyIndex=i;propertyMatched=true;}
                }
                if(!propertyMatched) {
                    r.hazardPropertyKey=selectedHazard.properties.front().key;
                    r.hazardPropertyValue=selectedHazard.properties.front().value;
                    s.dirty=true;
                }
                if(ImGui::Combo("Hazard property block",&propertyIndex,propertyLabels.data(),int(propertyLabels.size()))) {
                    r.hazardPropertyKey=selectedHazard.properties[size_t(propertyIndex)].key;
                    r.hazardPropertyValue=selectedHazard.properties[size_t(propertyIndex)].value;
                    s.dirty=true;
                }
                const auto& property=selectedHazard.properties[size_t(propertyIndex)];
                if(property.type==PropertyType::Choice&&!property.choices.empty()) {
                    std::vector<const char*> choices;
                    for(const auto& choice:property.choices) choices.push_back(choice.c_str());
                    int valueIndex=0;
                    for(int i=0;i<int(property.choices.size());++i) if(property.choices[size_t(i)]==r.hazardPropertyValue) valueIndex=i;
                    if(ImGui::Combo("Property value",&valueIndex,choices.data(),int(choices.size()))) {r.hazardPropertyValue=property.choices[size_t(valueIndex)];s.dirty=true;}
                } else if(property.type==PropertyType::Toggle) {
                    bool enabled=r.hazardPropertyValue=="true";
                    if(ImGui::Checkbox("Property enabled",&enabled)) {r.hazardPropertyValue=enabled?"true":"false";s.dirty=true;}
                } else {
                    copyText(s.propertyValue,sizeof(s.propertyValue),r.hazardPropertyValue);
                    if(ImGui::InputText("Property value",s.propertyValue,sizeof(s.propertyValue))) {r.hazardPropertyValue=s.propertyValue;s.dirty=true;}
                }
            } else {
                r.hazardPropertyKey.clear();
                r.hazardPropertyValue.clear();
            }
            const char* actions[]={"Ignore damage","Damage multiplier"};
            int action=r.ignoreDamage?0:1;
            if (ImGui::Combo("THEN action",&action,actions,2)) { r.ignoreDamage=action==0; s.dirty=true; }
            if (!r.ignoreDamage&&ImGui::SliderFloat("Damage multiplier",&r.damageMultiplier,0.0f,5.0f,"%.2fx")) s.dirty=true;
        }
        if (actionButton("Delete selected rule")) { s.project.hazardRules.erase(s.project.hazardRules.begin()+s.selectedRule); s.selectedRule=-1; s.dirty=true; }
    }
    section("BLOCK PALETTE");
    ImGui::BulletText("IF Pikmin Type is [your Pikmin]");
    ImGui::BulletText("AND Hazard Type is [your hazard]");
    ImGui::BulletText("AND Hazard Effect is [your effect]");
    ImGui::BulletText("AND Hazard Property is [value you defined]");
    ImGui::BulletText("THEN Ignore Damage / Apply Damage Multiplier");
}

void drawBulborbs(EditorState& s)
{
    section("CUSTOM BULBORBS");
    if (actionButton("+ Create Bulborb", true)) {
        BulborbDefinition b; b.id=makeId("bulborb",s.project.bulborbs.size()); b.name="New Bulborb"; b.model="swallow";
        s.project.bulborbs.push_back(b); s.selectedBulborb=int(s.project.bulborbs.size())-1; s.dirty=true;
    }
    for(int i=0;i<int(s.project.bulborbs.size());++i) {
        ImGui::PushID(4000+i);
        if(ImGui::Selectable(s.project.bulborbs[size_t(i)].name.c_str(),s.selectedBulborb==i,false,ImVec2(0,42))) s.selectedBulborb=i;
        ImGui::PopID();
    }
    if(s.selectedBulborb<0||s.selectedBulborb>=int(s.project.bulborbs.size())) return;
    auto& b=s.project.bulborbs[size_t(s.selectedBulborb)];
    copyText(s.name,sizeof(s.name),b.name); copyText(s.id,sizeof(s.id),b.id);
    section("ENEMY STATS");
    if(ImGui::InputText("Name",s.name,sizeof(s.name))) {b.name=s.name;s.dirty=true;}
    if(ImGui::InputText("ID",s.id,sizeof(s.id))) {b.id=s.id;s.dirty=true;}
    if(ImGui::SliderInt("Health",&b.health,1,5000)) s.dirty=true;
    if(ImGui::SliderInt("Contact damage",&b.damage,0,1000)) s.dirty=true;
    if(ImGui::SliderFloat("Movement speed",&b.speed,0.1f,5.0f,"%.1f")) s.dirty=true;
    const auto& enemyModels=nectar::enemyTypes();
    std::vector<const char*> modelLabels;
    int modelIndex=0;
    for(size_t i=0;i<enemyModels.size();++i) {
        modelLabels.push_back(enemyModels[i].label);
        if(enemyModels[i].id==b.model) modelIndex=int(i);
    }
    if(ImGui::Combo("Base enemy model",&modelIndex,modelLabels.data(),int(modelLabels.size()))) {
        b.model=enemyModels[size_t(modelIndex)].id;s.dirty=true;
    }
    ImGui::TextWrapped("This selects an existing in-game enemy model as the base. Custom 3D mesh import for new Bulborbs is still separate.");
    section("ATTACK BUILDER");
    if(actionButton("+ Add attack")) { AttackDefinition a; a.id=makeId("attack",b.attacks.size()); a.name="New attack"; b.attacks.push_back(a); s.selectedAttack=int(b.attacks.size())-1;s.dirty=true; }
    for(int i=0;i<int(b.attacks.size());++i) {
        ImGui::PushID(5000+i);
        if(ImGui::Selectable(b.attacks[size_t(i)].name.c_str(),s.selectedAttack==i,false,ImVec2(0,40))) s.selectedAttack=i;
        ImGui::PopID();
    }
    if(s.selectedAttack>=0&&s.selectedAttack<int(b.attacks.size())) {
        auto& a=b.attacks[size_t(s.selectedAttack)];
        copyText(s.attackName,sizeof(s.attackName),a.name);
        if(ImGui::InputText("Attack name",s.attackName,sizeof(s.attackName))) {a.name=s.attackName;s.dirty=true;}
        const char* triggers[]={"On sight","On touch","On low health","On timer"};
        int trigger=std::min(int(a.trigger),3);
        if(ImGui::Combo("Trigger",&trigger,triggers,4)) {a.trigger=AttackTrigger(trigger);s.dirty=true;}
        const char* actions[]={"Contact damage","Projectile","Area effect","Apply status","Summon enemy","Knockback"};
        int action=int(a.action);
        if(ImGui::Combo("Attack action",&action,actions,6)) {a.action=AttackAction(action);s.dirty=true;}
        if(ImGui::SliderFloat("Damage",&a.damage,0.0f,500.0f,"%.1f")) s.dirty=true;
        if(ImGui::SliderFloat("Range (100 game units per 1)",&a.range,0.0f,30.0f,"%.1f")) s.dirty=true;
        if(ImGui::SliderFloat("Cooldown",&a.cooldownSeconds,0.0f,60.0f,"%.1f s")) s.dirty=true;
        if(a.action==AttackAction::ApplyStatus) {
            copyText(s.attackEffect,sizeof(s.attackEffect),a.effect);
            if(ImGui::InputText("Status ID (FIRE / POISON / DAMAGE)",s.attackEffect,sizeof(s.attackEffect))) {a.effect=s.attackEffect;s.dirty=true;}
        }
        if(a.action==AttackAction::Summon) {
            const auto& summonTypes=nectar::enemyTypes();
            std::vector<const char*> summonLabels;
            std::vector<std::string> summonIds;
            int summonIndex=0;
            for(const auto& type:summonTypes) if(type.teki>=0) {
                summonLabels.push_back(type.label);summonIds.push_back(type.id);
                if(type.id==a.projectile) summonIndex=int(summonIds.size())-1;
            }
            if(!summonLabels.empty()&&ImGui::Combo("Summon enemy",&summonIndex,summonLabels.data(),int(summonLabels.size()))) {
                a.projectile=summonIds[size_t(summonIndex)];s.dirty=true;
            }
        } else if(a.action==AttackAction::Projectile) {
            ImGui::TextWrapped("Uses the selected base enemy's built-in projectile behavior.");
        }
        copyText(s.attackAnimation,sizeof(s.attackAnimation),a.animation);
        if(ImGui::InputText("Animation clip ID (preview only)",s.attackAnimation,sizeof(s.attackAnimation))) {a.animation=s.attackAnimation;s.dirty=true;}
        section("TEST ATTACK TRIGGER");
        static bool testVisible=false,testTouching=false,testCustom=false;
        static float testHealth=1.0f,testElapsed=0.0f;
        ImGui::Checkbox("Target visible",&testVisible);
        ImGui::Checkbox("Target touching",&testTouching);
        ImGui::Checkbox("Custom trigger signal",&testCustom);
        ImGui::SliderFloat("Owner health fraction",&testHealth,0.0f,1.0f);
        ImGui::SliderFloat("Elapsed seconds",&testElapsed,0.0f,60.0f);
        AttackContext context;
        context.targetVisible=testVisible;context.targetTouching=testTouching;
        context.ownerHealthFraction=testHealth;context.elapsedSeconds=testElapsed;
        context.customTrigger=testCustom;
        const bool triggered=shouldTriggerAttack(a,context);
        ImGui::TextWrapped("Trigger test: %s",triggered?"READY TO FIRE":"Waiting for trigger");
        if(actionButton("Delete selected attack")) {b.attacks.erase(b.attacks.begin()+s.selectedAttack);s.selectedAttack=-1;s.dirty=true;}
    }
    section("ANIMATION TIMELINE");
    if(actionButton("+ Create animation")) { AnimationClip c; c.id=makeId("animation",b.animations.size());c.name="New animation";b.animations.push_back(c);s.selectedClip=int(b.animations.size())-1;s.dirty=true; }
    for(int i=0;i<int(b.animations.size());++i) {
        ImGui::PushID(6000+i);
        if(ImGui::Selectable(b.animations[size_t(i)].name.c_str(),s.selectedClip==i,false,ImVec2(0,40))) s.selectedClip=i;
        ImGui::PopID();
    }
    if(s.selectedClip>=0&&s.selectedClip<int(b.animations.size())) {
        auto& c=b.animations[size_t(s.selectedClip)];
        copyText(s.clipName,sizeof(s.clipName),c.name);
        if(ImGui::InputText("Animation name",s.clipName,sizeof(s.clipName))) {c.name=s.clipName;s.dirty=true;}
        if(ImGui::SliderFloat("Duration",&c.durationSeconds,0.1f,30.0f,"%.1f s")) s.dirty=true;
        if(ImGui::Checkbox("Loop animation",&c.loop)) s.dirty=true;
        if(actionButton("+ Add keyframe")) { AnimationKeyframe f; f.timeSeconds=c.keyframes.empty()?0.0f:std::min(c.durationSeconds,c.keyframes.back().timeSeconds+0.1f);c.keyframes.push_back(f);s.selectedFrame=int(c.keyframes.size())-1;s.dirty=true; }
        if(!c.keyframes.empty()) {
            std::vector<float> times; times.reserve(c.keyframes.size());
            for(const auto& f:c.keyframes) times.push_back(f.timeSeconds);
            ImGui::Text("Timeline (tap a keyframe)");
            const float width=ImGui::GetContentRegionAvail().x;
            ImDrawList* dl=ImGui::GetWindowDrawList(); const ImVec2 p=ImGui::GetCursorScreenPos();
            dl->AddLine(ImVec2(p.x,p.y+12),ImVec2(p.x+width,p.y+12),IM_COL32(255,255,255,180),3.0f);
            for(int i=0;i<int(times.size());++i) {
                const float x=p.x+width*(times[size_t(i)]/std::max(0.1f,c.durationSeconds));
                dl->AddCircleFilled(ImVec2(x,p.y+12),8.0f, i==s.selectedFrame?IM_COL32(255,160,40,255):IM_COL32(90,210,110,255));
                ImGui::SetCursorScreenPos(ImVec2(x-16,p.y-4));
                ImGui::PushID(7000+i);
                if(ImGui::InvisibleButton("keyframe",ImVec2(32,32))) s.selectedFrame=i;
                ImGui::PopID();
            }
            ImGui::SetCursorScreenPos(ImVec2(p.x,p.y+38)); ImGui::Dummy(ImVec2(width,1));
            if(s.selectedFrame>=0&&s.selectedFrame<int(c.keyframes.size())) {
                auto& f=c.keyframes[size_t(s.selectedFrame)];
                const bool timeChanged=ImGui::SliderFloat("Keyframe time",&f.timeSeconds,0.0f,c.durationSeconds,"%.2f s");
                if(timeChanged) s.dirty=true;
                if(ImGui::SliderFloat("Move X",&f.moveX,-10.0f,10.0f)) s.dirty=true;
                if(ImGui::SliderFloat("Move Y",&f.moveY,-10.0f,10.0f)) s.dirty=true;
                if(ImGui::SliderFloat("Move Z",&f.moveZ,-10.0f,10.0f)) s.dirty=true;
                copyText(s.propertyValue,sizeof(s.propertyValue),f.pose);
                if(ImGui::InputText("Pose / animation asset",s.propertyValue,sizeof(s.propertyValue))) {f.pose=s.propertyValue;s.dirty=true;}
                section("RIG JOINTS");
                if(ImGui::SliderFloat("Body tilt",&f.bodyAngle,-80.0f,80.0f,"%.0f deg")) s.dirty=true;
                if(ImGui::SliderFloat("Head tilt",&f.headAngle,-80.0f,80.0f,"%.0f deg")) s.dirty=true;
                if(ImGui::SliderFloat("Left arm",&f.leftArmAngle,-120.0f,120.0f,"%.0f deg")) s.dirty=true;
                if(ImGui::SliderFloat("Right arm",&f.rightArmAngle,-120.0f,120.0f,"%.0f deg")) s.dirty=true;
                if(ImGui::SliderFloat("Left leg",&f.leftLegAngle,-90.0f,90.0f,"%.0f deg")) s.dirty=true;
                if(ImGui::SliderFloat("Right leg",&f.rightLegAngle,-90.0f,90.0f,"%.0f deg")) s.dirty=true;
                if(timeChanged) {
                    const float selectedTime=f.timeSeconds;
                    std::sort(c.keyframes.begin(),c.keyframes.end(),[](const auto& a,const auto& b){return a.timeSeconds<b.timeSeconds;});
                    auto nearest=std::min_element(c.keyframes.begin(),c.keyframes.end(),[&](const auto& a,const auto& b) {
                        return std::fabs(a.timeSeconds-selectedTime)<std::fabs(b.timeSeconds-selectedTime);
                    });
                    s.selectedFrame=int(std::distance(c.keyframes.begin(),nearest));
                }
            }
            section("MOTION PREVIEW");
            if(ImGui::Button(s.previewPlaying?"Pause preview":"Play preview",ImVec2(180,44))) s.previewPlaying=!s.previewPlaying;
            if(s.previewPlaying) {
                s.previewTime+=ImGui::GetIO().DeltaTime;
                if(s.previewTime>=c.durationSeconds) {
                    if(c.loop) s.previewTime=std::fmod(s.previewTime,std::max(0.1f,c.durationSeconds));
                    else {s.previewTime=c.durationSeconds;s.previewPlaying=false;}
                }
            }
            ImGui::SliderFloat("Preview time",&s.previewTime,0.0f,c.durationSeconds,"%.2f s");
            const AnimationSample pose=sampleAnimation(c,s.previewTime);
            const float px=pose.moveX,py=pose.moveY;
            ImGui::BeginChild("##motion-preview",ImVec2(0,132),true);
            ImDrawList* preview=ImGui::GetWindowDrawList();
            const ImVec2 origin=ImGui::GetCursorScreenPos();
            const ImVec2 area=ImGui::GetContentRegionAvail();
            preview->AddRectFilled(origin,ImVec2(origin.x+area.x,origin.y+104),IM_COL32(18,54,24,255),12.0f);
            preview->AddLine(ImVec2(origin.x+12,origin.y+96),ImVec2(origin.x+area.x-12,origin.y+96),IM_COL32(140,180,140,100),1.0f);
            auto pointFrom=[](const ImVec2& start,float degrees,float length) {
                const float radians=degrees*3.14159265f/180.0f;
                return ImVec2(start.x+std::sin(radians)*length,start.y-std::cos(radians)*length);
            };
            const ImVec2 hip(origin.x+area.x*0.5f+px*3.0f,origin.y+82.0f-py*3.0f);
            const ImVec2 shoulders=pointFrom(hip,pose.bodyAngle,25.0f);
            const ImVec2 head=pointFrom(shoulders,pose.headAngle,13.0f);
            const ImVec2 leftShoulder(shoulders.x-7.0f,shoulders.y+6.0f);
            const ImVec2 rightShoulder(shoulders.x+7.0f,shoulders.y+6.0f);
            const ImVec2 leftHand=pointFrom(leftShoulder,-90.0f+pose.leftArmAngle,19.0f);
            const ImVec2 rightHand=pointFrom(rightShoulder,90.0f+pose.rightArmAngle,19.0f);
            const ImVec2 leftHip(hip.x-5.0f,hip.y);
            const ImVec2 rightHip(hip.x+5.0f,hip.y);
            const ImVec2 leftFoot=pointFrom(leftHip,200.0f+pose.leftLegAngle,22.0f);
            const ImVec2 rightFoot=pointFrom(rightHip,160.0f+pose.rightLegAngle,22.0f);
            const ImU32 bodyColor=IM_COL32(255,168,54,255);
            const ImU32 outline=IM_COL32(255,235,190,255);
            preview->AddLine(hip,shoulders,bodyColor,9.0f);
            preview->AddLine(leftShoulder,leftHand,bodyColor,6.0f);
            preview->AddLine(rightShoulder,rightHand,bodyColor,6.0f);
            preview->AddLine(leftHip,leftFoot,bodyColor,7.0f);
            preview->AddLine(rightHip,rightFoot,bodyColor,7.0f);
            preview->AddCircleFilled(head,9.0f,bodyColor,20);
            preview->AddCircle(head,9.0f,outline,20,2.0f);
            preview->AddCircleFilled(shoulders,4.0f,outline,12);
            preview->AddCircleFilled(hip,4.0f,outline,12);
            ImGui::Dummy(ImVec2(area.x,108));
            ImGui::EndChild();
            ImGui::Text("Pose asset: %s",pose.pose.empty()?"(none)":pose.pose.c_str());
            ImGui::Text("Position: X %.2f  Y %.2f  Z %.2f",pose.moveX,pose.moveY,pose.moveZ);
            ImGui::TextWrapped("Animate the body, head, arms and legs at each keyframe. This is an editable 2D rig preview; custom 3D mesh skinning and in-game animation playback still need the game animation runtime hookup.");
        }
    }
}

bool exportPlayableMap(EditorState& s, MapDefinition& map)
{
    namespace fs = std::filesystem;
    if (s.dataDirectory.empty()) {
        s.exportMessage = "The game data folder is not available. Choose the Android data folder first.";
        return false;
    }
    s.project.id=s.projectId;
    s.project.name=s.projectName;
    s.project.author=s.author;
    const auto issues = validateProject(s.project);
    for (const auto& issue : issues) if (issue.error) {
        s.exportMessage = "Fix project validation errors before exporting: " + issue.message;
        return false;
    }
    if(!saveProject(s)) {
        s.exportMessage="The project could not be saved. Fix its validation errors before exporting.";
        return false;
    }

    nectar::MapDoc doc = nectar::defaultMapDoc();
    doc.name = map.name;
    doc.author = s.project.author;
    doc.modes = nectar::MAPMODE_VS;
    doc.symmetric = false;
    doc.minX = -1600.0; doc.maxX = 1600.0;
    doc.minZ = -900.0; doc.maxZ = 900.0;
    doc.terrain = nectar::DocTerrain{};
    doc.terrain.none = true;
    doc.terrain.grid = false;
    doc.terrain.heights.clear();
    doc.terrain.floor.clear();
    doc.terrain.water.clear();
    doc.terrain.layers.clear();
    doc.terrain.palette.clear();
    doc.blocks.clear();
    const double tileW = (doc.maxX-doc.minX)/double(map.width);
    const double tileH = (doc.maxZ-doc.minZ)/double(map.height);
    const nectar::DocMaterial floorMaterial{"courses/practice/practice.mod",14,2,0};
    const nectar::DocMaterial wallMaterial{"courses/practice/practice.mod",0,1,0};
    for (int y=0;y<map.height;++y) for (int x=0;x<map.width;++x) {
        const size_t at=size_t(y*map.width+x);
        const int tile=at<map.tiles.size()?map.tiles[at]:int(MapTile::Empty);
        if(tile==int(MapTile::Empty)) continue;
        nectar::DocBlock block;
        block.x=doc.minX+(double(x)+0.5)*tileW;
        block.z=doc.minZ+(double(y)+0.5)*tileH;
        block.sx=tileW; block.sz=tileH; block.sy=60.0;
        if(tile==int(MapTile::Wall)) {block.kind="wall";block.sy=180.0;block.material=wallMaterial;}
        else if(tile==int(MapTile::Water)) {block.kind="water";block.sy=80.0;block.material=floorMaterial;}
        else {block.kind="ground";block.material=floorMaterial;}
        doc.blocks.push_back(block);
    }
    for(const auto& object:map.objects) {
        const double x=doc.minX+(double(object.x)+0.5)*tileW;
        const double z=doc.minZ+(double(object.y)+0.5)*tileH;
        if(object.kind=="enemy") {
            bool known=false;
            for(const auto& type:nectar::enemyTypes()) if(type.id==object.assetId) known=true;
            if(known) {nectar::DocEnemy enemy;enemy.type=object.assetId;enemy.x=x;enemy.z=z;doc.enemies.push_back(enemy);}
            else {
                const BulborbDefinition* customBulborb=nullptr;
                for(const auto& bulborb:s.project.bulborbs) if(bulborb.id==object.assetId) {customBulborb=&bulborb;break;}
                if(customBulborb) {
                    bool baseKnown=false;
                    for(const auto& type:nectar::enemyTypes()) if(type.id==customBulborb->model) baseKnown=true;
                    nectar::DocEnemy enemy;enemy.type=baseKnown?customBulborb->model:"swallow";
                    enemy.x=x;enemy.z=z;doc.enemies.push_back(enemy);
                }
            }
        } else if(object.kind=="object") {
            bool known=false;
            for(const auto& type:nectar::objectKinds()) if(type.id==object.assetId) known=true;
            if(known) {nectar::DocObject nativeObject;nativeObject.kind=object.assetId;nativeObject.x=x;nativeObject.z=z;doc.objects.push_back(nativeObject);}
        } else if(object.kind=="spawn") {
            doc.bases[0]={0,x,z,0.0,{}};
            doc.bases[1]={1,-x,-z,3.141592653589793,{}};
        }
    }

    const std::string mapJson=nectar::writeMapDoc(doc);
    nectar::MapDoc checked;
    std::string error;
    if(!nectar::parseMapDoc(mapJson,checked,error)) {
        s.exportMessage="Open Nectar rejected the generated map: "+error;
        return false;
    }
    std::error_code ec;
    fs::path parent=fs::u8path(s.dataDirectory)/"user"/"maps";
    fs::create_directories(parent,ec);
    if(ec) {s.exportMessage="Could not create the game's maps folder: "+ec.message();return false;}
    fs::path destination=parent/fs::u8path(map.id);
    for(int suffix=2;fs::exists(destination,ec)&&!ec;++suffix)
        destination=parent/fs::u8path(map.id+"_"+std::to_string(suffix));
    const std::string installedId=destination.filename().u8string();
    if(installedId!=map.id) {
        map.id=installedId;
        s.dirty=true;
        if(!saveProject(s)) {s.exportMessage="The map folder name changed, but the updated project could not be saved.";return false;}
    }
    fs::create_directories(destination,ec);
    if(ec) {s.exportMessage="Could not create the map folder: "+ec.message();return false;}
    {
        std::ofstream out(destination/"map.json",std::ios::binary|std::ios::trunc);
        if(!out||!out.write(mapJson.data(),std::streamsize(mapJson.size()))) {
            s.exportMessage="Could not write map.json.";return false;
        }
    }
    std::string projectError;
    const std::string sidecar=writeProject(s.project,projectError);
    if(sidecar.empty()) {s.exportMessage="Map exported, but the Mod Studio sidecar could not be serialized: "+projectError;return false;}
    {
        std::ofstream out(destination/"modstudio.json",std::ios::binary|std::ios::trunc);
        if(!out||!out.write(sidecar.data(),std::streamsize(sidecar.size()))) {
            s.exportMessage="Map exported, but modstudio.json could not be written.";return false;
        }
    }
    s.exportMessage="Playable map installed in the game's Content list: "+destination.u8string()+
        ". Custom Pikmin stats/models, hazard effects and Bulborb stats/attacks run in VS. Custom 3D Bulborb meshes and animation clips are not played in-game yet.";
    return true;
}

void resizeMap(MapDefinition& map, int width, int height)
{
    std::vector<int> resized(size_t(width * height), int(MapTile::Floor));
    for (int y=0;y<std::min(height,map.height);++y)
        for (int x=0;x<std::min(width,map.width);++x)
            if (size_t(y*map.width+x)<map.tiles.size()) resized[size_t(y*width+x)]=map.tiles[size_t(y*map.width+x)];
    map.width=width; map.height=height; map.tiles=std::move(resized);
    for (auto& object:map.objects) { object.x=std::clamp(object.x,0,width-1); object.y=std::clamp(object.y,0,height-1); }
}

void drawMaps(EditorState& s)
{
    section("TOUCH MAP EDITOR");
    if(actionButton("+ Create map",true)) {
        MapDefinition map; map.id=makeId("map",s.project.maps.size()); map.name="New map";
        map.tiles.assign(size_t(map.width*map.height),int(MapTile::Floor));
        s.project.maps.push_back(map); s.selectedMap=int(s.project.maps.size())-1; s.dirty=true;
    }
    for(int i=0;i<int(s.project.maps.size());++i) {
        ImGui::PushID(8000+i);
        if(ImGui::Selectable(s.project.maps[size_t(i)].name.c_str(),s.selectedMap==i,0,ImVec2(0,42))) s.selectedMap=i;
        ImGui::PopID();
    }
    if(s.selectedMap<0||s.selectedMap>=int(s.project.maps.size())) {
        ImGui::TextWrapped("Create a map to start placing floor, walls, water, hazards and spawn tiles.");
        return;
    }
    auto& map=s.project.maps[size_t(s.selectedMap)];
    copyText(s.name,sizeof(s.name),map.name); copyText(s.id,sizeof(s.id),map.id);
    if(ImGui::InputText("Map name",s.name,sizeof(s.name))) {map.name=s.name;s.dirty=true;}
    if(ImGui::InputText("Map ID",s.id,sizeof(s.id))) {map.id=s.id;s.dirty=true;}
    int width=map.width,height=map.height;
    const bool widthChanged=ImGui::SliderInt("Width",&width,4,32);
    const bool heightChanged=ImGui::SliderInt("Height",&height,4,32);
    if(widthChanged||heightChanged) {resizeMap(map,width,height);s.dirty=true;}
    const char* tiles[]={"Empty","Floor","Wall","Water","Hazard","Spawn"};
    ImGui::Text("Selected paint tile");
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("Tile type",&s.mapTile,tiles,6);
    ImGui::TextWrapped("Tap any square to paint it. The grid scrolls vertically on smaller screens.");
    ImGui::BeginChild("##map-grid",ImVec2(0,260),true,ImGuiWindowFlags_HorizontalScrollbar);
    const float cell=36.0f;
    const char* symbols[]={".","F","#","W","H","S"};
    for(int y=0;y<map.height;++y) {
        for(int x=0;x<map.width;++x) {
            if(x) ImGui::SameLine(0,3);
            const size_t at=size_t(y*map.width+x);
            const int value=at<map.tiles.size()?map.tiles[at]:int(MapTile::Floor);
            const char* label=value>=0&&value<6?symbols[value]:"?";
            ImGui::PushID(y*map.width+x);
            if(ImGui::Button(label,ImVec2(cell,cell))) {if(at>=map.tiles.size())map.tiles.resize(size_t(map.width*map.height),int(MapTile::Floor));map.tiles[at]=s.mapTile;s.dirty=true;}
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    section("PLACE ENEMIES, OBJECTS AND HAZARDS");
    static int objectKind=0;
    const char* kinds[]={"enemy","object","hazard","spawn"};
    ImGui::Combo("Object type",&objectKind,kinds,4);
    ImGui::InputText("Asset / hazard ID",s.propertyKey,sizeof(s.propertyKey));
    static int objectX=0,objectY=0;
    ImGui::SliderInt("Object X",&objectX,0,std::max(0,map.width-1));
    ImGui::SliderInt("Object Y",&objectY,0,std::max(0,map.height-1));
    if(actionButton("+ Place on map")) {
        MapObjectDefinition object;
        object.id=makeId("object",map.objects.size()); object.kind=kinds[objectKind];
        object.assetId=s.propertyKey; object.x=objectX; object.y=objectY;
        map.objects.push_back(object); s.dirty=true;
    }
    for(size_t i=0;i<map.objects.size();++i) {
        ImGui::PushID(9000+int(i));
        ImGui::Text("%s: %s (%d, %d)",map.objects[i].kind.c_str(),map.objects[i].assetId.c_str(),map.objects[i].x,map.objects[i].y);
        ImGui::SameLine();
        if(ImGui::SmallButton("Remove")) {map.objects.erase(map.objects.begin()+int(i));s.dirty=true;ImGui::PopID();break;}
        ImGui::PopID();
    }
    section("BUILD PLAYABLE MAP");
    if(actionButton("Build and install map in Open Nectar",true)) exportPlayableMap(s,map);
    if(!s.exportMessage.empty()) ImGui::TextWrapped("%s",s.exportMessage.c_str());
}

} // namespace

void drawModStudioPage(const std::string& dataDirectory)
{
    EditorState& s=editor();
    s.dataDirectory=dataDirectory;
    loadIfNeeded(s,dataDirectory);
    ImGui::BeginChild("##modstudio-page",ImVec2(0,0),false,ImGuiWindowFlags_AlwaysVerticalScrollbar);
    ImGui::Text("MOD STUDIO");
    ImGui::TextWrapped("Create Pikmin, hazards, block rules, Bulborb attacks and animation timelines.");
    drawProject(s);
    ImGui::Spacing();
    const char* pages[]={"Pikmin","Hazards","Blocks","Bulborbs","Maps"};
    const float pageButtonWidth=(ImGui::GetContentRegionAvail().x-24.0f)/5.0f;
    for(int i=0;i<5;++i) {
        if(i) ImGui::SameLine(0,6);
        if(ImGui::Button(pages[i],ImVec2(pageButtonWidth,44))) s.page=i;
    }
    ImGui::Separator();
    switch(s.page) {
    case 0: drawPikmin(s); break;
    case 1: drawHazards(s); break;
    case 2: drawBlocks(s); break;
    case 3: drawBulborbs(s); break;
    default: drawMaps(s); break;
    }
    ImGui::Spacing();
    section("SAVE PROJECT");
    ImGui::TextWrapped("%s",s.filePath.c_str());
    if(actionButton(s.dirty?"Save changes":"Save project",true)) {
        if(saveProject(s)) ImGui::OpenPopup("Saved##modstudio");
        else ImGui::OpenPopup("Save failed##modstudio");
    }
    if(ImGui::BeginPopup("Saved##modstudio")) {ImGui::Text("Project saved.");ImGui::EndPopup();}
    if(ImGui::BeginPopup("Save failed##modstudio")) {ImGui::TextWrapped("Fix validation errors and try again."); for(const auto& issue:validateProject(s.project)) if(issue.error) ImGui::BulletText("%s",issue.message.c_str());ImGui::EndPopup();}
    ImGui::EndChild();
}

} // namespace pikmin::launcher
