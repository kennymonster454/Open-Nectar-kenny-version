#include "nectar_modstudio/project.h"

#include <cmath>
#include <cstdio>

int main()
{
    using namespace nectar::modstudio;
    ModProject project;
    project.id="mod-test";
    project.name="Mod Studio test";
    project.pikmin.push_back({"red","Red Test","",100,12,1.2f,""});
    HazardDefinition hazard;
    hazard.id="fungi"; hazard.name="Fungi"; hazard.hazardType="FUNGI"; hazard.effect="POISON";
    hazard.properties.push_back({"spore_level","Spore level",PropertyType::Choice,"high",{"low","high"}});
    project.hazards.push_back(hazard);
    HazardRule rule;
    rule.pikminType="red"; rule.hazardType="FUNGI"; rule.hazardEffect="POISON";
    rule.hazardPropertyKey="spore_level"; rule.hazardPropertyValue="high"; rule.ignoreDamage=true;
    project.hazardRules.push_back(rule);
    BulborbDefinition bulborb;
    bulborb.id="test_bulborb"; bulborb.name="Test Bulborb";
    AttackDefinition attack;
    attack.id="bite"; attack.name="Bite"; attack.trigger=AttackTrigger::OnTouch;
    attack.action=AttackAction::ContactDamage; attack.damage=20; attack.cooldownSeconds=2;
    bulborb.attacks.push_back(attack);
    AnimationClip clip;
    clip.id="walk"; clip.name="Walk"; clip.durationSeconds=1; clip.loop=true;
    clip.keyframes.push_back({0.0f,"idle",0,0,0,0,0,0,0,0,0});
    clip.keyframes.push_back({1.0f,"step",10,2,4,20,10,30,-30,15,-15});
    bulborb.animations.push_back(clip);
    project.bulborbs.push_back(bulborb);
    MapDefinition map;
    map.id="test_map"; map.name="Test Map"; map.width=4; map.height=4;
    map.tiles.assign(16,int(MapTile::Floor));
    map.objects.push_back({"spawn_1","spawn","",1,1});
    project.maps.push_back(map);

    const auto issues=validateProject(project);
    if(!issues.empty()) { std::fprintf(stderr,"validation failed: %s\n",issues.front().message.c_str()); return 1; }
    std::string error;
    const std::string json=writeProject(project,error);
    if(json.empty()) { std::fprintf(stderr,"write failed: %s\n",error.c_str()); return 2; }
    ModProject loaded;
    if(!parseProject(json,loaded,error)) { std::fprintf(stderr,"parse failed: %s\n",error.c_str()); return 3; }
    if(loaded.hazards.size()!=1||loaded.maps.size()!=1||loaded.bulborbs.size()!=1||loaded.hazardRules.size()!=1) return 4;
    if(loaded.pikmin[0].baseColor!="red") return 10;
    if(hazardDamageMultiplier(loaded,"red","FUNGI","POISON","spore_level","high")!=0.0f) return 5;
    if(hazardDamageMultiplier(loaded,"red","FUNGI","POISON","spore_level","low")!=1.0f) return 6;
    AttackContext context; context.targetTouching=true;
    if(!shouldTriggerAttack(loaded.bulborbs[0].attacks[0],context)) return 7;
    const AnimationSample sample=sampleAnimation(loaded.bulborbs[0].animations[0],0.5f);
    if(std::fabs(sample.moveX-5.0f)>0.001f||std::fabs(sample.moveY-1.0f)>0.001f) return 8;
    if(std::fabs(sample.bodyAngle-10.0f)>0.001f||std::fabs(sample.leftArmAngle-15.0f)>0.001f) return 9;
    std::puts("nectar_modstudio_test: OK");
    return 0;
}
