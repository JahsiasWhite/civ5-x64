// How units look and fight: from the art files into the database. The decomp's files keep pointers in 32 bits, and use
// parts of Visual C++'s own library.
#include "art_files.h"
#include "art_xml.h"
#include "Database/Connection.h"
#include "Database/Results.h"
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace {

// Nothing if the file doesn't give it.
template <class T> struct Setting {
    bool given = false;
    T value{};
};

struct UnitArt {
    struct Member {
        std::string type;
        int count;
    };
    std::string type, formation, flagAtlas, iconAtlas;
    Setting<int> damageStates, flagIcon, portrait;
    std::vector<Member> members;
};

struct Weapon {
    bool used = false;
    std::string id, hitEffect, typeTag, typeSoundTag;
    Setting<float> visKillStrengthMin, visKillStrengthMax, projectileSpeed, projectileTurnRateMin, projectileTurnRateMax,
        hitEffectScale, hitRadius, childEffectScale, areaDamageDelay, missTargetSlopRadius;
    Setting<bool> continuousFire, waitForEffectCompletion, targetGround, isDropped;
};

enum { ACTIONS = 6, ACTION_WEAPONS = 2 };

struct Combat {
    std::string enableActions, disableActions, rushAttackFormation;
    Setting<float> moveRadius, shortMoveRadius, chargeRadius, attackRadius, rangedAttackRadius, moveRate, shortMoveRate,
        turnRateMin, turnRateMax, turnFacingRateMin, turnFacingRateMax, rollRateMin, rollRateMax, pitchRateMin, pitchRateMax,
        losRadiusScale, targetRadius, targetHeight, attackAltitude, altitudeDecelerationDistance;
    Setting<bool> hasShortRangedAttack, hasLongRangedAttack, hasLeftRightAttack, hasStationaryMelee,
        hasStationaryRangedAttack, hasRefaceAfterCombat, hasIndependentWeaponFacing, hasOpponentTracking,
        hasCollisionAttack, onlyTurnInMovementActions, lastToDie;
    Setting<int> reformBeforeCombat;
    Weapon weapons[ACTIONS][ACTION_WEAPONS];
};

struct MemberArt {
    std::string type, model, materialTypeTag, materialTypeSoundTag, domain;
    Setting<float> scale, zOffset;
    Combat combat;
};

// By name. The original goes by the names' checksums.
typedef std::map<std::string, const MemberArt*> Templates;

bool Read(const XmlNode_004a5200& node, const char* name, std::string& text)
{
    XmlNode_004a5200 child;
    const char* value;
    unsigned int length;
    if (!node.FirstChild(&child, name, (unsigned int)std::strlen(name)) || !child.GetAscii(&value, &length))
        return false;
    text.assign(value, length);
    return true;
}

bool ReadValue(XmlNode_004a5200& node, float& value) { return node.ReadFloat(&value); }
bool ReadValue(XmlNode_004a5200& node, int& value) { return node.ReadInt(&value); }
bool ReadValue(XmlNode_004a5200& node, bool& value) { return node.ReadBool(&value); }

// f_004a4f50, f_004a8420
template <class T> bool Read(const XmlNode_004a5200& node, const char* name, T& value)
{
    XmlNode_004a5200 child;
    return node.FirstChild(&child, name, (unsigned int)std::strlen(name)) && ReadValue(child, value);
}

template <class T> void Read(const XmlNode_004a5200& node, const char* name, Setting<T>& setting)
{
    T value;
    if (Read(node, name, value)) {
        setting.given = true;
        setting.value = value;
    }
}

// f_004a9490
UnitArt ReadUnit(const XmlNode_004a5200& node)
{
    UnitArt art;
    Read(node, "Type", art.type);
    art.type = art.type.substr(0, 0x7f);
    Read(node, "Formation", art.formation);
    Read(node, "DamageStates", art.damageStates);
    Read(node, "UnitFlagAtlas", art.flagAtlas);
    Read(node, "UnitFlagIconOffset", art.flagIcon);
    Read(node, "IconAtlas", art.iconAtlas);
    Read(node, "PortraitIndex", art.portrait);

    XmlNode_004a5200 member;
    if (!node.FirstChild(&member, "UnitMemberArt", 13))
        return art;
    std::string type;
    do {
        int count = 0;
        if (Read(member, "MemberType", type) && Read(member, "MemberCount", count) && count > 0)
            art.members.push_back({type, count});
    } while (member.NextSibling(&member, "UnitMemberArt", 13));
    return art;
}

// f_004a8b70. The original also reads "Usage", which the database has no place for.
void ReadWeapon(const XmlNode_004a5200& node, Weapon& weapon)
{
    weapon.used = true;
    std::string id;
    if (Read(node, "ID", id) && !id.empty())
        weapon.id = id;
    Read(node, "fVisKillStrengthMin", weapon.visKillStrengthMin);
    Read(node, "fVisKillStrengthMax", weapon.visKillStrengthMax);
    Read(node, "fProjectileSpeed", weapon.projectileSpeed);
    Read(node, "fProjectileTurnRateMin", weapon.projectileTurnRateMin);
    Read(node, "fProjectileTurnRateMax", weapon.projectileTurnRateMax);
    Read(node, "HitEffect", weapon.hitEffect);
    Read(node, "fHitEffectScale", weapon.hitEffectScale);
    Read(node, "fProjectileChildEffectScale", weapon.childEffectScale);
    Read(node, "fHitRadius", weapon.hitRadius);
    Read(node, "fMissTargetSlopRadius", weapon.missTargetSlopRadius);
    Read(node, "bContinuousFire", weapon.continuousFire);
    Read(node, "bTargetGround", weapon.targetGround);
    Read(node, "bIsDropped", weapon.isDropped);
    Read(node, "bWaitForEffectCompletion", weapon.waitForEffectCompletion);
    Read(node, "fAreaDamageDelay", weapon.areaDamageDelay);
    Read(node, "WeaponTypeTag", weapon.typeTag);
    Read(node, "WeaponTypeSoundOverrideTag", weapon.typeSoundTag);
}

void AddActions(const XmlNode_004a5200& node, const char* name, std::string& actions)
{
    std::string more;
    if (!Read(node, name, more))
        return;
    if (!actions.empty())
        actions += ' ';
    actions += more;
}

void ReadCombat(const XmlNode_004a5200& node, Combat& combat, const Templates& templates)
{
    std::string defaults;
    if (Read(node, "Defaults", defaults)) {
        const Templates::const_iterator it = templates.find(defaults);
        if (it != templates.end())
            combat = it->second->combat;
    }
    AddActions(node, "EnableActions", combat.enableActions);
    AddActions(node, "DisableActions", combat.disableActions);
    Read(node, "fMoveRadius", combat.moveRadius);
    Read(node, "fShortMoveRadius", combat.shortMoveRadius);
    Read(node, "fChargeRadius", combat.chargeRadius);
    Read(node, "fAttackRadius", combat.attackRadius);
    Read(node, "fRangedAttackRadius", combat.rangedAttackRadius);
    Read(node, "fMoveRate", combat.moveRate);
    Read(node, "fShortMoveRate", combat.shortMoveRate);
    Read(node, "fTurnRateMin", combat.turnRateMin);
    Read(node, "fTurnRateMax", combat.turnRateMax);
    Read(node, "fTurnFacingRateMin", combat.turnFacingRateMin);
    Read(node, "fTurnFacingRateMax", combat.turnFacingRateMax);
    Read(node, "fRollRateMin", combat.rollRateMin);
    Read(node, "fRollRateMax", combat.rollRateMax);
    Read(node, "fPitchRateMin", combat.pitchRateMin);
    Read(node, "fPitchRateMax", combat.pitchRateMax);
    Read(node, "fLOSRadiusScale", combat.losRadiusScale);
    Read(node, "fTargetRadius", combat.targetRadius);
    Read(node, "fTargetHeight", combat.targetHeight);
    Read(node, "bHasShortRangedAttack", combat.hasShortRangedAttack);
    Read(node, "bHasLongRangedAttack", combat.hasLongRangedAttack);
    Read(node, "bHasLeftRightAttack", combat.hasLeftRightAttack);
    Read(node, "bLastToDie", combat.lastToDie);
    Read(node, "bHasStationaryMelee", combat.hasStationaryMelee);
    Read(node, "bHasStationaryRangedAttack", combat.hasStationaryRangedAttack);
    Read(node, "bHasRefaceAfterCombat", combat.hasRefaceAfterCombat);
    Setting<bool> reform;
    Read(node, "bReformBeforeCombat", reform);
    if (reform.given) {
        combat.reformBeforeCombat.given = true;
        combat.reformBeforeCombat.value = reform.value;
    }
    Read(node, "iReformBeforeCombat", combat.reformBeforeCombat);
    Read(node, "bHasIndependentWeaponFacing", combat.hasIndependentWeaponFacing);
    Read(node, "bHasOpponentTracking", combat.hasOpponentTracking);
    Read(node, "bHasCollisionAttack", combat.hasCollisionAttack);
    Read(node, "fAttackAltitude", combat.attackAltitude);
    Read(node, "fAltitudeDecelerationDistance", combat.altitudeDecelerationDistance);
    // It reads fDeathRotationAmount too, which the database has no place for.
    Read(node, "bOnlyTurnInMovementActions", combat.onlyTurnInMovementActions);

    XmlNode_004a5200 action;
    // From the first weapon on, every element counts as one.
    if (node.FirstChild(&action, "Weapon", 6)) {
        int i = 0;
        do {
            XmlNode_004a5200 weapon;
            if (action.FirstChild(&weapon, "Weapon", 6)) {
                int j = 0;
                do {
                    ReadWeapon(weapon, combat.weapons[i][j]);
                    ++j;
                } while (weapon.NextSibling(&weapon, nullptr, 0) && j < ACTION_WEAPONS);
            } else {
                ReadWeapon(action, combat.weapons[i][0]);
            }
            ++i;
        } while (action.NextSibling(&action, nullptr, 0) && i < ACTIONS);
    }
    Read(node, "RushAttackFormation", combat.rushAttackFormation);
}

// f_004a99a0
void ReadMember(const XmlNode_004a5200& node, bool isTemplate, const Templates& templates, MemberArt& art)
{
    Read(node, "fScale", art.scale);
    Read(node, "fZOffset", art.zOffset);
    std::string type, model;
    if (!Read(node, "Type", type) || (!Read(node, "Granny", model) && !isTemplate))
        return;
    art.model = model.substr(0, 0x7f);
    art.type = type.substr(0, 0x7f);
    Read(node, "MaterialTypeTag", art.materialTypeTag);
    art.materialTypeTag = art.materialTypeTag.substr(0, 0x1f);
    Read(node, "MaterialTypeSoundOverrideTag", art.materialTypeSoundTag);
    art.materialTypeSoundTag = art.materialTypeSoundTag.substr(0, 0x1f);
    Read(node, "Domain", art.domain);
    XmlNode_004a5200 combat;
    if (node.FirstChild(&combat, "Combat", 6))
        ReadCombat(combat, art.combat, templates);
}

// Fills in a statement from left to right.
class Row {
public:
    explicit Row(Database::Results& insert) : m_insert(insert) {}
    ~Row()
    {
        m_insert.Execute();
        m_insert.Reset();
    }
    Row& operator<<(const std::string& text)
    {
        m_insert.Bind(++m_column, text.c_str(), true);
        return *this;
    }
    Row& operator<<(int value)
    {
        m_insert.Bind(++m_column, value);
        return *this;
    }
    template <class T> Row& operator<<(const Setting<T>& setting)
    {
        ++m_column;
        if (setting.given)
            m_insert.Bind(m_column, setting.value);
        else
            m_insert.BindNULL(m_column);
        return *this;
    }

private:
    Database::Results& m_insert;
    int m_column = 0;
};

// f_004ab6d0
void WriteUnits(Database::Connection& database, const XmlDocuments& documents)
{
    Database::Results units, members;
    database.Execute(units, "INSERT INTO ArtDefine_UnitInfos(Type, DamageStates, Formation, UnitFlagAtlas, UnitFlagIconOffset, "
        "IconAtlas, PortraitIndex) VALUES (?, ?, ?, ?, ?, ?, ?);", -1);
    database.Execute(members, "INSERT INTO ArtDefine_UnitInfoMemberInfos(UnitInfoType, UnitMemberInfoType, NumMembers) "
        "VALUES (?, ?, ?);", -1);
    std::set<std::string> done;
    for (const XmlDocument_004fed30& document : documents) {
        XmlNode_004a5200 node;
        if (!FindElement_00626710(&node, &document, "UnitArtInfo", "UnitArtInfos"))
            continue;
        do {
            const UnitArt art = ReadUnit(node);
            if (!done.insert(art.type).second)
                continue;
            Row(units) << art.type << art.damageStates << art.formation << art.flagAtlas << art.flagIcon << art.iconAtlas << art.portrait;
            for (const UnitArt::Member& member : art.members)
                Row(members) << art.type << member.type << member.count;
        } while (node.NextSibling(&node, "UnitArtInfo", 11));
    }
}

void ReadTemplates(const XmlDocuments& documents, std::list<MemberArt>& arts, Templates& templates)
{
    for (const XmlDocument_004fed30& document : documents) {
        // A file without the first kind isn't searched for the second.
        for (const char* name : {"UnitMemberTemplate", "UnitMemberArtInfo"}) {
            XmlNode_004a5200 node;
            if (!FindElement_00626710(&node, &document, name, "UnitMemberTemplates"))
                break;
            do {
                arts.emplace_back();
                ReadMember(node, true, templates, arts.back());
                if (!arts.back().type.empty())
                    templates[arts.back().type] = &arts.back();
            } while (node.NextSibling(&node, name, (unsigned int)std::strlen(name)));
        }
    }
}

// f_004aba00
void WriteMembers(Database::Connection& database, const XmlDocuments& documents)
{
    std::list<MemberArt> arts;
    Templates templates;
    ReadTemplates(documents, arts, templates);

    Database::Results members, combats, weapons;
    database.Execute(members, "INSERT INTO ArtDefine_UnitMemberInfos(Type, Scale, ZOffset, Domain, Model, MaterialTypeTag, "
        "MaterialTypeSoundOverrideTag) VALUES(?,?,?,?,?,?,?);", -1);
    database.Execute(combats, "INSERT INTO ArtDefine_UnitMemberCombats (UnitMemberType, EnableActions, DisableActions, MoveRadius, "
        "ShortMoveRadius, ChargeRadius, AttackRadius, RangedAttackRadius, MoveRate, ShortMoveRate, TurnRateMin, TurnRateMax, "
        "TurnFacingRateMin, TurnFacingRateMax, RollRateMin, RollRateMax, PitchRateMin, PitchRateMax, LOSRadiusScale, "
        "TargetRadius, TargetHeight, HasShortRangedAttack, HasLongRangedAttack, HasLeftRightAttack, HasStationaryMelee, "
        "HasStationaryRangedAttack, HasRefaceAfterCombat, ReformBeforeCombat, HasIndependentWeaponFacing, HasOpponentTracking, "
        "HasCollisionAttack, AttackAltitude, AltitudeDecelerationDistance, OnlyTurnInMovementActions, RushAttackFormation, "
        "LastToDie) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?);", -1);
    database.Execute(weapons, "INSERT INTO ArtDefine_UnitMemberCombatWeapons(UnitMemberType, \"Index\", SubIndex, ID, "
        "VisKillStrengthMin, VisKillStrengthMax, ProjectileSpeed, ProjectileTurnRateMin, ProjectileTurnRateMax, HitEffect, "
        "HitEffectScale, HitRadius, ProjectileChildEffectScale, AreaDamageDelay, ContinuousFire, WaitForEffectCompletion, "
        "TargetGround, IsDropped, WeaponTypeTag, WeaponTypeSoundOverrideTag, MissTargetSlopRadius) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", -1);
    std::set<std::string> done;
    for (const XmlDocument_004fed30& document : documents) {
        XmlNode_004a5200 node;
        if (!FindElement_00626710(&node, &document, "UnitMemberArtInfo", "UnitMemberArtInfos"))
            continue;
        do {
            MemberArt art;
            ReadMember(node, false, templates, art);
            if (!done.insert(art.type).second)
                continue;
            Row(members) << art.type << art.scale << art.zOffset << art.domain << art.model << art.materialTypeTag << art.materialTypeSoundTag;
            const Combat& c = art.combat;
            Row(combats) << art.type << c.enableActions << c.disableActions << c.moveRadius << c.shortMoveRadius << c.chargeRadius
                << c.attackRadius << c.rangedAttackRadius << c.moveRate << c.shortMoveRate << c.turnRateMin << c.turnRateMax
                << c.turnFacingRateMin << c.turnFacingRateMax << c.rollRateMin << c.rollRateMax << c.pitchRateMin << c.pitchRateMax
                << c.losRadiusScale << c.targetRadius << c.targetHeight << c.hasShortRangedAttack << c.hasLongRangedAttack
                << c.hasLeftRightAttack << c.hasStationaryMelee << c.hasStationaryRangedAttack << c.hasRefaceAfterCombat
                << c.reformBeforeCombat << c.hasIndependentWeaponFacing << c.hasOpponentTracking << c.hasCollisionAttack
                << c.attackAltitude << c.altitudeDecelerationDistance << c.onlyTurnInMovementActions << c.rushAttackFormation
                << c.lastToDie;
            for (int i = 0; i < ACTIONS; ++i) {
                for (int j = 0; j < ACTION_WEAPONS; ++j) {
                    const Weapon& w = c.weapons[i][j];
                    if (w.used)
                        Row(weapons) << art.type << i << j << w.id << w.visKillStrengthMin << w.visKillStrengthMax << w.projectileSpeed
                            << w.projectileTurnRateMin << w.projectileTurnRateMax << w.hitEffect << w.hitEffectScale << w.hitRadius
                            << w.childEffectScale << w.areaDamageDelay << w.continuousFire << w.waitForEffectCompletion
                            << w.targetGround << w.isDropped << w.typeTag << w.typeSoundTag << w.missTargetSlopRadius;
                }
            }
        } while (node.NextSibling(&node, "UnitMemberArtInfo", 17));
    }
}

}

// f_00626ac0
void LoadXmlDocuments(const std::vector<std::string>& files, XmlDocuments& documents)
{
    for (const std::string& file : files) {
        documents.emplace_back();
        if (!documents.back().Load(file.c_str()))
            documents.pop_back();
    }
}

void LoadUnitArt(const std::vector<std::string>& files, Database::Connection& database)
{
    XmlDocuments documents;
    LoadXmlDocuments(files, documents);
    WriteUnits(database, documents);
    WriteMembers(database, documents);
}
