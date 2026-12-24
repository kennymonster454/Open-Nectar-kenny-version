#include "pc_modstudio_runtime.h"

#include "Piki.h"
#include "PikiMgr.h"
#include "ItemMgr.h"
#include "Interactions.h"
#include "teki.h"
#include "mods/pc_vs_map.h"
#include "pc_coop.h"
#include "nectar_modstudio/project.h"
#include "system.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
struct ContactState {
    float elapsed = 0.0f;
};
std::unordered_map<Piki*,ContactState> sContacts;
struct TekiState {
    std::string id;
    std::vector<float> attackTimers;
    int mapSerial = -1;
    bool hasTargetVelocity = false;
    float targetX = 0.0f, targetY = 0.0f, targetZ = 0.0f;
};
std::unordered_map<BTeki*,TekiState> sTekiStates;

const char* baseColorName(int color)
{
    // Piki::pikiColors order: blue, red, yellow.
    switch(color) {
    case 0: return "blue";
    case 1: return "red";
    default: return "yellow";
    }
}

const nectar::modstudio::HazardDefinition* findHazardAt(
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

const nectar::modstudio::HazardDefinition* findHazard(
    const nectar::modstudio::ModProject& project,
    const nectar::modstudio::MapDefinition& map,int x,int y)
{
    if(const auto* direct=findHazardAt(project,map,x,y)) return direct;
    const int offsets[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
    for(const auto& offset:offsets) {
        const int nx=x+offset[0],ny=y+offset[1];
        if(nx<0||ny<0||nx>=map.width||ny>=map.height) continue;
        const auto* nearby=findHazardAt(project,map,nx,ny);
        if(nearby&&nearby->spreads) return nearby;
    }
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
    if(!piki||!pc_vs_active()) return nullptr;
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


void pc_modstudio_runtime_tick_teki(BTeki* teki)
{
    if(!teki||!teki->isAlive()||!pc_vs_active()) {if(teki)sTekiStates.erase(teki);return;}
    const auto* world=pc_vs_map();
    const auto* project=pc_vs_modstudio_project();
    const auto* map=pc_vs_modstudio_map();
    if(!world||!project||!map||map->width<=0||map->height<=0||
       world->maxX<=world->minX||world->maxZ<=world->minZ) {
        sTekiStates.erase(teki);
        return;
    }
    TekiState& state=sTekiStates[teki];
    const int mapSerial=pc_vs_map_serial();
    if(state.mapSerial!=mapSerial) {state=TekiState{};state.mapSerial=mapSerial;}
    const nectar::modstudio::BulborbDefinition* definition=nullptr;
    if(!state.id.empty()) {
        for(const auto& bulborb:project->bulborbs) if(bulborb.id==state.id) {definition=&bulborb;break;}
    }
    if(!definition) {
        const float nx=(teki->mSRT.t.x-world->minX)/(world->maxX-world->minX);
        const float nz=(teki->mSRT.t.z-world->minZ)/(world->maxZ-world->minZ);
        const int cellX=int(std::floor(nx*map->width));
        const int cellY=int(std::floor(nz*map->height));
        for(const auto& object:map->objects) {
            if(object.kind!="enemy"||object.x!=cellX||object.y!=cellY) continue;
            for(const auto& bulborb:project->bulborbs)
                if(bulborb.id==object.assetId) {definition=&bulborb;break;}
            if(definition) break;
        }
    }
    if(!definition) {sTekiStates.erase(teki);return;}
    if(state.id!=definition->id) {
        state.id=definition->id;
        state.attackTimers.clear();
        for(const auto& attack:definition->attacks)
            state.attackTimers.push_back(std::max(0.1f,attack.cooldownSeconds));
        if(definition->attacks.empty()) state.attackTimers.push_back(1.0f);
        teki->mMaxHealth=float(std::max(1,definition->health));
        teki->mHealth=teki->mMaxHealth;
    }
    const float dt=std::max(0.0f,gsys->getFrameTime());
    for(float& timer:state.attackTimers) timer+=dt;
    const auto& velocity=teki->mTargetVelocity;
    if(!state.hasTargetVelocity||std::fabs(velocity.x-state.targetX)>0.001f||
       std::fabs(velocity.y-state.targetY)>0.001f||std::fabs(velocity.z-state.targetZ)>0.001f) {
        teki->mTargetVelocity.scale(std::max(0.1f,definition->speed));
        state.targetX=teki->mTargetVelocity.x;
        state.targetY=teki->mTargetVelocity.y;
        state.targetZ=teki->mTargetVelocity.z;
        state.hasTargetVelocity=true;
    }

    struct NearbyPiki { Piki* piki; float distanceSquared; bool touching; };
    std::vector<NearbyPiki> targets;
    bool touching=false;
    if(pikiMgr) {
        Iterator iter(pikiMgr);
        CI_LOOP(iter) {
            Piki* piki=static_cast<Piki*>(*iter);
            if(!piki||!piki->isAlive()) continue;
            const float dx=piki->mSRT.t.x-teki->mSRT.t.x;
            const float dz=piki->mSRT.t.z-teki->mSRT.t.z;
            const float d2=dx*dx+dz*dz;
            const float touchRadius=teki->getTekiCollisionSize()+piki->getCentreSize();
            const bool inTouch=d2<=touchRadius*touchRadius;
            if(inTouch) touching=true;
            targets.push_back({piki,d2,inTouch});
        }
    }
    if(definition->attacks.empty()) {
        if(touching&&state.attackTimers[0]>=1.0f) {
            for(const auto& target:targets) if(target.touching)
                target.piki->stimulate(InteractAttack(teki,nullptr,float(definition->damage),false));
            state.attackTimers[0]=0.0f;
        }
        return;
    }
    for(size_t i=0;i<definition->attacks.size();++i) {
        const auto& attack=definition->attacks[i];
        const float range=std::max(0.1f,attack.range)*100.0f;
        const float rangeSquared=range*range;
        bool inRange=false,inContact=false;
        for(const auto& target:targets) {
            if(target.distanceSquared<=rangeSquared) inRange=true;
            if(target.touching) inContact=true;
        }
        nectar::modstudio::AttackContext context;
        context.targetVisible=inRange;
        context.targetTouching=inContact;
        context.ownerHealthFraction=teki->mMaxHealth>0.0f?teki->mHealth/teki->mMaxHealth:1.0f;
        context.elapsedSeconds=state.attackTimers[i];
        const float cooldown=std::max(0.1f,attack.cooldownSeconds);
        if(state.attackTimers[i]<cooldown||!nectar::modstudio::shouldTriggerAttack(attack,context)) continue;
        if(attack.action==nectar::modstudio::AttackAction::Summon) {
            for(const auto& enemy:nectar::enemyTypes())
                if(enemy.id==attack.projectile&&enemy.teki>=0) {teki->spawnTeki(enemy.teki);break;}
            state.attackTimers[i]=0.0f;
            continue;
        }
        for(const auto& target:targets) {
            if(target.distanceSquared>rangeSquared) continue;
            if(attack.action==nectar::modstudio::AttackAction::ContactDamage&&!target.touching) continue;
            if(attack.action==nectar::modstudio::AttackAction::Custom) {
                target.piki->stimulate(InteractFlick(teki,80.0f,attack.damage,teki->mSRT.rot.y));
            } else if(attack.action==nectar::modstudio::AttackAction::Projectile) {
                teki->shootBall(*target.piki);
            } else if(attack.action==nectar::modstudio::AttackAction::ApplyStatus) {
                if(attack.effect=="FIRE") target.piki->stimulate(InteractFire(teki,attack.damage));
                else if(attack.effect=="POISON"||attack.effect=="DAMAGE") {
                    target.piki->mHealth-=std::max(0.0f,attack.damage);
                    if(target.piki->mHealth<=0.0f) target.piki->kill(true);
                }
            } else {
                target.piki->stimulate(InteractAttack(teki,nullptr,attack.damage,false));
            }
        }
        state.attackTimers[i]=0.0f;
    }
}

void pc_modstudio_runtime_forget_piki(Piki* piki) { if(piki) sContacts.erase(piki); }
void pc_modstudio_runtime_forget_teki(BTeki* teki) { if(teki) sTekiStates.erase(teki); }

void pc_modstudio_runtime_tick(Piki* piki)
{
    if(!piki||!piki->isAlive()||!pc_vs_active()) {if(piki)sContacts.erase(piki);return;}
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
