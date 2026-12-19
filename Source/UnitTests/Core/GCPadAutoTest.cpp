// Copyright 2026 Gekko contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Added 2026-12-19 for automatic Gekko Port 1 regression coverage.

#include <memory>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "Common/IniFile.h"
#include "Common/Product.h"
#include "Core/HW/GCPadEmu.h"
#include "InputCommon/ControllerInterface/ControllerInterface.h"
#include "InputCommon/GCPadStatus.h"

namespace
{
class TestDevice final : public ciface::Core::Device
{
  class Key final : public Input
  {
  public:
    explicit Key(std::string name) : m_name(std::move(name)) {}
    std::string GetName() const override { return m_name; }
    ControlState GetState() const override { return m_name == "Button A" || m_name == "Z"; }

  private:
    std::string m_name;
  };

public:
  explicit TestDevice(std::string source) : m_source(std::move(source))
  {
    if (m_source == "DInput")
      AddInput(new Key("Z"));
    else
      for (const auto* name : {"Button A", "Start", "Left X+", "Left Y+"})
        AddInput(new Key(name));
  }
  std::string GetName() const override { return m_source == "DInput" ? "Keyboard Mouse" : "Gamepad"; }
  std::string GetSource() const override { return m_source; }

private:
  std::string m_source;
};

class TestDevices final : public ControllerInterface
{
public:
  void Connect(std::string source)
  {
    m_devices.emplace_back(std::make_shared<TestDevice>(std::move(source)));
  }
  void Disconnect() { m_devices.pop_back(); }
};

class GCPadAutoTest : public testing::Test
{
protected:
  void SetUp() override
  {
    Common::Product::Init("gekko.exe");
    devices.Connect("DInput");
    pad.LoadDefaults(devices);
  }
  void TearDown() override { Common::Product::Init("gekko.exe"); }

  TestDevices devices;
  GCPad pad{0};
};

TEST_F(GCPadAutoTest, StartupReconnectAndSavedDefaults)
{
  Common::IniFile::Section saved("GCPad1");
  pad.SaveConfig(&saved);
  devices.Connect("XInput");
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_A);
  Common::IniFile::Section after("GCPad1");
  pad.SaveConfig(&after);
  EXPECT_EQ(saved.GetValues(), after.GetValues());

  pad.LoadConfig(&after);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_A);
  devices.Disconnect();
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B);
  for (const auto* source : {"SDL", "WGInput"})
  {
    devices.Connect(source);
    pad.UpdateReferences(devices);
    EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_A);
    devices.Disconnect();
    pad.UpdateReferences(devices);
  }
}

TEST_F(GCPadAutoTest, CustomKeyboardAndExplicitProfileSurviveHotplug)
{
  Common::IniFile::Section profile("Profile");
  pad.SaveConfig(&profile);
  devices.Connect("XInput");
  pad.LoadConfig(&profile);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B);

  Common::IniFile::Section edited("GCPad1");
  pad.SaveConfig(&edited);
  edited.Set("Buttons/X", std::string("`Z`"));
  pad.LoadConfig(&edited);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B | PAD_BUTTON_X);
  Common::IniFile::Section after("GCPad1");
  pad.SaveConfig(&after);
  EXPECT_EQ(edited.GetValues(), after.GetValues());
}

TEST_F(GCPadAutoTest, GamepadBeforeKeyboardAndCustomGamepad)
{
  devices.Disconnect();
  devices.Connect("SDL");
  pad.LoadDefaults(devices);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_A);

  Common::IniFile::Section custom("GCPad1");
  custom.Set("Device", std::string("SDL/0/Gamepad"));
  custom.Set("Buttons/Y", std::string("`Button A`"));
  pad.LoadConfig(&custom);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_Y);
  devices.Disconnect();
  devices.Connect("XInput");
  pad.UpdateReferences(devices);
  EXPECT_FALSE(pad.GetInput().isConnected);
  devices.Connect("SDL");
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_Y);
}

TEST_F(GCPadAutoTest, LiveEditDisablesAutomaticBindings)
{
  devices.Connect("XInput");
  pad.UpdateReferences(devices);
  ASSERT_EQ(pad.GetInput().button, PAD_BUTTON_A);
  auto* buttons = pad.GetGroup(PadGroup::Buttons);
  buttons->SetControlExpression(2, "`Z`");
  pad.UpdateSingleControlReference(devices, buttons->controls[2]->control_ref.get());
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B | PAD_BUTTON_X);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B | PAD_BUTTON_X);
}

TEST_F(GCPadAutoTest, OtherPortsAndBroadwayKeepKeyboard)
{
  devices.Connect("XInput");
  GCPad second(1);
  second.LoadDefaults(devices);
  second.UpdateReferences(devices);
  EXPECT_EQ(second.GetInput().button, PAD_BUTTON_B);
  Common::Product::Init("broadway.exe");
  pad.LoadDefaults(devices);
  pad.UpdateReferences(devices);
  EXPECT_EQ(pad.GetInput().button, PAD_BUTTON_B);
}
}  // namespace
