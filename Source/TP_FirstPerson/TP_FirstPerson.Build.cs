// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.IO;

public class TP_FirstPerson : ModuleRules
{
	public TP_FirstPerson(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Vendored Lua is statically linked. Only project scripts and the MIT notice ship.
		bool withLua = Target.Platform == UnrealTargetPlatform.Win64;
		PrivateDefinitions.Add("CROSSLINE_WITH_LUA=" + (withLua ? "1" : "0"));
		if (withLua)
		{
			string luaRoot = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "ThirdParty", "Lua"));
			PrivateIncludePaths.Add(Path.Combine(luaRoot, "5.4.8", "src"));
			PublicAdditionalLibraries.Add(Path.Combine(luaRoot, "Win64", "lua54.lib"));
			RuntimeDependencies.Add("$(ProjectDir)/Content/Crossline/Scripts/*.lua", StagedFileType.UFS);
			RuntimeDependencies.Add("$(ProjectDir)/ThirdParty/Lua/LICENSE.txt", StagedFileType.NonUFS);
		}

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"DeveloperSettings",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate", "SlateCore", "NavigationSystem"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "AudioMixer" });

		PublicIncludePaths.AddRange(new string[] {
			"TP_FirstPerson",
			"TP_FirstPerson/Variant_Shooter",
			"TP_FirstPerson/Variant_Shooter/AI",
			"TP_FirstPerson/Variant_Shooter/UI",
			"TP_FirstPerson/Variant_Shooter/Weapons"
		});
	}
}
