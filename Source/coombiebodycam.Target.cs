// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;
using System.Collections.Generic;

public class coombiebodycamTarget : TargetRules
{
	public coombiebodycamTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
#if UE_5_9_OR_LATER
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
#else
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
#endif

		ExtraModuleNames.AddRange( new string[] { "coombiebodycam" } );
	}
}
