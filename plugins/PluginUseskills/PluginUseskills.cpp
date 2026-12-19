#include "PluginUseskills.h"


#include <GWCA/Constants/Constants.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Utilities/Hook.h>

#include <Utils/GuiUtils.h>
#include "GWCA/Managers/ChatMgr.h"

#include <GWCA/Managers/AgentMgr.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/MemoryMgr.h>
#include <Utils/TextUtils.h>
#include <Defines.h>
#include <Logger.h>
#include <GWCA/Managers/SkillbarMgr.h>
#include <GWCA/Constants/Skills.h>
#include <GWCA/GameEntities/Skill.h>

bool IsMapReady()
{
    return GW::Map::GetInstanceType() != GW::Constants::InstanceType::Loading && !GW::Map::GetIsObserving() && GW::MemoryMgr::GetGWWindowHandle() == GetActiveWindow();
}

constexpr auto useskill_syntax = "'/useskills [slot]...' starts using the skills on recharge.\n"
                                 "Use the skill numbers instead of [slot]... (e.g. '/useskills 1 2 7').\n"
                                 "Use '/useskills [stop|off|slot|0]' to stop all skills.";

struct SkillToUse {
    uint32_t slot = 0; // 1-8 range
    float skill_usage_delay = 0.f;
    clock_t skill_timer = clock();
    void Update();
};

struct SkillCompare {
    bool operator()(const struct SkillToUse l, const struct SkillToUse r) const
    {
        return l.slot < r.slot;
    }
};

std::set<SkillToUse, SkillCompare> skills_to_use{};

namespace {
    GW::HookEntry ChatCmd_HookEntry;
}

DLLAPI ToolboxPlugin* ToolboxPluginInstance()
{
    static PluginUseskills instance;
    return &instance;
}

template <typename CharT, typename NumT>
bool Parse(const CharT* str, NumT* val, int base = 10);

template <> inline bool Parse<wchar_t, unsigned int>(const wchar_t* str, unsigned int* val, int base) {
    if (!str) return false;
    wchar_t* end;
    *val = wcstoul(str, &end, base);
    return str != end && errno != ERANGE;
}

bool ParseUInt(const wchar_t* str, unsigned int* val, int base = 10)
{
    return Parse(str, val, base);
}

void CHAT_CMD_FUNC(CmdUseSkills)
{
    if (!IsMapReady()) {
        return;
    }
    if (argc < 2) {
        Log::Warning(useskill_syntax);
        return;
    }
    skills_to_use.clear();
    for (int i = 1; i < argc; i++) {
        const std::wstring arg1 = TextUtils::ToLower(argv[i]);
        if (arg1 == L"stop" || arg1 == L"off" || arg1 == L"0") {
            skills_to_use.clear();
            return;
        }
        uint32_t num = 0;
        if (!ParseUInt(argv[i], &num) || num > 8) {
            Log::Warning(useskill_syntax);
            skills_to_use.clear();
            return;
        }
        struct SkillToUse skill_to_use;
        skill_to_use.slot = num;
        skills_to_use.insert(skill_to_use);
    }
}

void PluginUseskills::Initialize(ImGuiContext* ctx, const ImGuiAllocFns allocator_fns, const HMODULE toolbox_dll)
{
    ToolboxPlugin::Initialize(ctx, allocator_fns, toolbox_dll);
    GW::Chat::CreateCommand(&ChatCmd_HookEntry, L"useskills", CmdUseSkills);
}

void PluginUseskills::SignalTerminate()
{
    ToolboxPlugin::SignalTerminate();
    GW::Chat::DeleteCommand(&ChatCmd_HookEntry);
}

bool PluginUseskills::CanTerminate() {
    return true;
}

void PluginUseskills::Update(float delta) {
    if (delta == 0.f) {
        return;
    }
    if (GW::Map::GetInstanceType() != GW::Constants::InstanceType::Explorable || GW::Map::GetIsObserving()) {
        skills_to_use.clear();
        return;
    }
    for (auto it = skills_to_use.begin(); it != skills_to_use.end(); ++it) {
        struct SkillToUse skill_to_use = (*it);
        skill_to_use.Update();
    }
}

void SkillToUse::Update()
{
    if (!slot) {
        return;
    }
    if ((clock() - skill_timer) / 1000.0f < skill_usage_delay) {
        return;
    }
    const auto skillbar = GW::SkillbarMgr::GetPlayerSkillbar();
    if (!skillbar || !skillbar->IsValid()) {
        slot = 0;
        return;
    }
    const auto lslot = slot - 1;
    const GW::SkillbarSkill& skill = skillbar->skills[lslot];
    if (skill.skill_id == GW::Constants::SkillID::No_Skill) {
        slot = 0;
        return;
    }
    const auto skilldata_ptr = GW::SkillbarMgr::GetSkillConstantData(skill.skill_id);
    if (!skilldata_ptr) {
        slot = 0;
        return;
    }
    const GW::Skill& skilldata = *skilldata_ptr;
    if ((skilldata.adrenaline == 0 && skill.GetRecharge() == 0) || (skilldata.adrenaline > 0 && skill.adrenaline_a == skilldata.adrenaline)) {
        const auto wait_for_queue = !(skilldata.type == GW::Constants::SkillType::Shout || skilldata.type == GW::Constants::SkillType::Stance || skilldata.type == GW::Constants::SkillType::PetAttack);
        if (wait_for_queue && skillbar->cast_array.size()) return; // Don't use skill if we've got something queued
        GW::SkillbarMgr::UseSkill(lslot, GW::Agents::GetTargetId());
        skill_usage_delay = std::max(skilldata.activation + skilldata.aftercast, 0.25f); // a small flat delay of .3s for ping and to avoid spamming in case of bad target
        skill_timer = clock();
    }
}
