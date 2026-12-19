#pragma once

#include <ToolboxPlugin.h>

class PluginUseskills : public ToolboxPlugin {
public:
    PluginUseskills() = default;
    ~PluginUseskills() override = default;

    const char* Name() const override { return "Useskills Plugin"; }

    void Initialize(ImGuiContext* ctx, ImGuiAllocFns allocator_fns, HMODULE toolbox_dll) override;
    void SignalTerminate() override;
    bool CanTerminate() override;
    void Update(float delta) override;
};
