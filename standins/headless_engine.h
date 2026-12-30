// The engine as the gameplay DLL sees it, with no graphics, sound or network.
#pragma once
#include "CvGameCoreDLLPCH.h"
#include "generated/NullEngine.h"
#include "script_system.h"

class HeadlessUserInterface : public NullUserInterface {
public:
    void* QueryInterface(GUID id) override;

protected:
    void Destroy() override {}
};

class HeadlessEngine : public NullEngineUtility {
public:
    void* QueryInterface(GUID id) override;
    bool IsHost() const override { return true; }
    bool CanAdvanceTurn() override { return true; }
    bool allAICivsProcessedThisTurn() const override { return true; }
    int getTurnsPerMinute() override { return 60; }  // only used for the play time in statistics
    ICvEngineScriptSystem1* GetScriptSystem() override { return &m_scripts; }

    HeadlessUserInterface* UserInterface() { return &m_interface; }
    ScriptSystem& Scripts() { return m_scripts; }

protected:
    void Destroy() override {}

private:
    HeadlessUserInterface m_interface;
    ScriptSystem m_scripts;
};
