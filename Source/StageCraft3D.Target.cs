// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

// The game target is named after the product, not the project: UAT names the packaged launcher stub after the target
// (WinPlatform.Automation.cs, code-based projects), so players get StageCraft3D.exe and StageCraft3D-Win64-Shipping.exe.
// The .uproject, the modules (/Script/ModularSceneBuilder.*), the editor target and the players' Saved folder
// (%LOCALAPPDATA%\ModularSceneBuilder) keep the project name, so saves, config sections and Blueprints are unaffected.
public class StageCraft3DTarget : TargetRules
{
	public StageCraft3DTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("ModularSceneBuilder");
		ExtraModuleNames.Add("StageCraftSkyCreator");
	}
}
