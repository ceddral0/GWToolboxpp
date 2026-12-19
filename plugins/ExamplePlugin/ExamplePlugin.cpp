#include "ExamplePlugin.h"


#include <GWCA/Constants/Constants.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Utilities/Hook.h>

#include <Utils/GuiUtils.h>
#include "GWCA/Managers/ChatMgr.h"

#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/MemoryMgr.h>
#include <Utils/TextUtils.h>
#include <Defines.h>
#include <Logger.h>
#include <GWCA/Managers/SkillbarMgr.h>
#include <GWCA/Constants/Skills.h>

bool IsMapReady()
{
    return GW::Map::GetInstanceType() != GW::Constants::InstanceType::Loading && !GW::Map::GetIsObserving() && GW::MemoryMgr::GetGWWindowHandle() == GetActiveWindow();
}

constexpr auto useskill_syntax = "'/useskill [slot]' starts using the skill on recharge.\n"
                                 "Use the skill number instead of [slot] (e.g. '/useskill 5').\n"
                                 "Use '/useskill [stop|off|slot|0]' to stop the skill.";

struct SkillToUse {
    uint32_t slot = 0; // 1-8 range
    float skill_usage_delay = 0.f;
    clock_t skill_timer = clock();
    void Update();
} skill_to_use;

namespace {
    GW::HookEntry ChatCmd_HookEntry;
}

DLLAPI ToolboxPlugin* ToolboxPluginInstance()
{
    static ExamplePlugin instance;
    return &instance;
}

void ExamplePlugin::DrawSettings()
{
    if (!toolbox_handle) {
        return;
    }
    ImGui::Text("Hi");
}

void ExamplePlugin::LoadSettings(const wchar_t* folder)
{
    ToolboxPlugin::LoadSettings(folder);
}

void ExamplePlugin::SaveSettings(const wchar_t* folder)
{
    ToolboxPlugin::SaveSettings(folder);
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
    const std::wstring arg1 = TextUtils::ToLower(argv[1]);
    if (arg1 == L"stop" || arg1 == L"off") {
        skill_to_use.slot = 0;
        return;
    }
    uint32_t num = 0;
    if (!TextUtils::ParseUInt(argv[1], &num) || num > 8) {
        Log::Warning(useskill_syntax);
        return;
    }
    skill_to_use.slot = (skill_to_use.slot == num) ? 0 : num;
    skill_to_use.skill_usage_delay = .0f;
}

void ExamplePlugin::Initialize(ImGuiContext* ctx, const ImGuiAllocFns allocator_fns, const HMODULE toolbox_dll)
{
    ToolboxPlugin::Initialize(ctx, allocator_fns, toolbox_dll);
    GW::Chat::CreateCommand(&ChatCmd_HookEntry, L"useskills", CmdUseSkills);
}

void ExamplePlugin::SignalTerminate()
{
    ToolboxPlugin::SignalTerminate();
    GW::Chat::DeleteCommand(&ChatCmd_HookEntry);
}

bool ExamplePlugin::CanTerminate() {
    return true;
}

void ExamplePlugin::Update(float delta) {
    skill_to_use.Update()
}

void SkillToUse::Update()
{
    if (!slot) {
        return;
    }
    if (GW::Map::GetInstanceType() != GW::Constants::InstanceType::Explorable || GW::Map::GetIsObserving()) {
        slot = 0;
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
    if (skill.skill_id == GW::Constants::SkillID::No_Skill || skill.skill_id == GW::Constants::SkillID::Mystic_Healing || skill.skill_id == GW::Constants::SkillID::Cautery_Signet) {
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

void ExamplePlugin::Draw(IDirect3DDevice9*)
{
    if (GW::Map::GetInstanceType() != GW::Constants::InstanceType::Loading) {
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    if (ImGui::Begin(Name(), GetVisiblePtr(), ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar)) {
        ImGui::Text("Example plugin: area loading...");
    }
    ImGui::End();
    ImGui::PopStyleColor();
}
