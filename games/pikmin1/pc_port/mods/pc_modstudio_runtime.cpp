#include "pc_modstudio_runtime.h"

#include "Piki.h"
#include "mods/pc_vs_map.h"
#include "nectar_modstudio/project.h"
#include "system.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace {
struct ContactState {
    float elapsed = 0.0f;
};
std::unordered_map<Piki*,ContactState> sContacts;

const char* baseColorName(int color)
{
    // Piki::pikiColors order: blue, red, yellow.
    switch(color) {
    case 0: return "blue";
    case 1: return "red";
    default: return "yellow";
    }
}

const nectar::modstudio::HazardDefinition* findHazard(
    const nectar::modstudio::ModProject& project,
    const nectar::modstudio::MapDefinition& map,int x,int y)
{
    std::string hazardId;
    for(const auto& object:map.objects)
        if(object.kind=="hazard"&&object.x==x&&object.y==y) {hazardId=object.assetId;break;}
    if(hazardId.empty()) {
        const size_t at=size_t(y*map.width+x);
        if(at>=map.tiles.size()||map.tiles[at]!=int(nectar::modstudio::MapTile::Hazard)) return nullptr;
        if(!project.hazards.empty()) return &project.hazards.front();
        return nullptr;
    }
    for(const auto& hazard:project.hazards)
        if(hazard.id==hazardId||hazard.hazardType==hazardId) return &hazard;
    return nullptr;
}

const nectar::modstudio::PikminDefinition* findPikmin(
    const nectar::modstudio::ModProject& project,int color)
{
    const std::string base=baseColorName(color);
    for(const auto& pikmin:project.pikmin) if(pikmin.baseColor==base) return &pikmin;
    return nullptr;
}
}

const nectar::modstudio::PikminDefinition* pc_modstudio_pikmin_definition(const Piki* piki)
{
    if(!piki) return nullptr;
    const auto* project=pc_vs_modstudio_project();
    return project?findPikmin(*project,piki->mColor):nullptr;
}

void pc_modstudio_apply_pikmin_stats(Piki* piki)
{
    const auto* definition=pc_modstudio_pikmin_definition(piki);
    if(!definition) return;
    piki->mMaxHealth=float(definition->health);
    piki->mHealth=piki->mMaxHealth;
}

void pc_modstudio_runtime_tick(Piki* piki)
{
    if(!piki||!piki->isAlive()) {if(piki)sContacts.erase(piki);return;}
    const auto* world=pc_vs_map();
    const auto* project=pc_vs_modstudio_project();
    const auto* map=pc_vs_modstudio_map();
    if(!world||!project||!map||map->width<=0||map->height<=0||
       world->maxX<=world->minX||world->maxZ<=world->minZ) {
        sContacts.erase(piki);
        return;
    }
    const float nx=(piki->mSRT.t.x-world->minX)/(world->maxX-world->minX);
    const float nz=(piki->mSRT.t.z-world->minZ)/(world->maxZ-world->minZ);
    const int x=int(std::floor(nx*map->width));
    const int y=int(std::floor(nz*map->height));
    if(x<0||y<0||x>=map->width||y>=map->height) {sContacts.erase(piki);return;}
    const auto* hazard=findHazard(*project,*map,x,y);
    if(!hazard) {sContacts.erase(piki);return;}

    const auto* pikminDefinition=findPikmin(*project,piki->mColor);
    const std::string pikminType=pikminDefinition?pikminDefinition->id:baseColorName(piki->mColor);
    float multiplier=nectar::modstudio::hazardDamageMultiplier(
        *project,pikminType,hazard->hazardType,hazard->effect);
    if(multiplier==1.0f) {
        for(const auto& property:hazard->properties) {
            const float candidate=nectar::modstudio::hazardDamageMultiplier(
                *project,pikminType,hazard->hazardType,hazard->effect,property.key,property.value);
            if(candidate!=1.0f) {multiplier=candidate;break;}
        }
    }
    if(multiplier<=0.0f) {sContacts.erase(piki);return;}

    ContactState& contact=sContacts[piki];
    const float dt=std::max(0.0f,gsys->getFrameTime());
    contact.elapsed+=dt;
    if(hazard->durationSeconds>0.0f&&contact.elapsed>hazard->durationSeconds) return;

    if(hazard->effect=="FIRE") {
        if(!piki->isFired()) piki->startFire();
    } else if(hazard->effect=="POISON"||hazard->effect=="DAMAGE") {
        piki->mHealth-=std::max(0.0f,hazard->strength)*multiplier*dt;
        if(piki->mHealth<=0.0f) {
            sContacts.erase(piki);
            piki->kill(true);
        }
    }
}
