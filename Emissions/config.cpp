class CfgPatches
{
	class Emissions
	{
		units[] = {};
		weapons[] = {};
		requiredVersion = 0.1;
		// VPPAdminTools is a hard dependency: the chat command /emission and its permission.
		// KPK is NOT required: the brick beeps only when the KPK mod is loaded (found by class name).
		requiredAddons[] = {"DZ_Data", "DZ_Scripts", "DZ_Sounds_Effects", "DZM_VPPAdminToolsScripts"};
	};
};

class CfgMods
{
	class Emissions
	{
		dir = "Emissions";
		name = "Emissions";
		credits = "";
		author = "ZloyDed.dll";
		authorID = "0";
		version = "0.1.0";
		extra = 0;
		type = "mod";
		hideName = 1;
		hidePicture = 1;
		picture = "";
		action = "";
		dependencies[] = {"Game", "World", "Mission"};
		// other mods can check #ifdef EMISSIONS and use Emission_Server.Get().IsActive()
		defines[] = {"EMISSIONS"};

		class defs
		{
			class gameScriptModule
			{
				value = "";
				files[] = {"Emissions/scripts/3_Game"};
			};
			class worldScriptModule
			{
				value = "";
				files[] = {"Emissions/scripts/4_World"};
			};
			class missionScriptModule
			{
				value = "";
				files[] = {"Emissions/scripts/5_Mission"};
			};
		};
	};
};

// Sounds are synthesised by source/gen_sounds.py. Every sound set name can be replaced in settings.json.
class CfgSoundShaders
{
	class Emission_Shader_Base
	{
		range = 60;
		volume = 1;
	};
	class Emission_Hum_Shader: Emission_Shader_Base
	{
		samples[] = {{"Emissions\data\sounds\em_hum", 1}};
	};
	class Emission_Roar_Shader: Emission_Shader_Base
	{
		samples[] = {{"Emissions\data\sounds\em_roar", 1}};
	};
	class Emission_Wave_Shader: Emission_Shader_Base
	{
		samples[] = {{"Emissions\data\sounds\em_wave", 1}};
	};
	class Emission_Start_Shader: Emission_Shader_Base
	{
		samples[] = {{"Emissions\data\sounds\em_start", 1}};
	};
	// crows are placed in the world around the player: heard from a direction
	class Emission_Crow_Shader
	{
		samples[] = {{"Emissions\data\sounds\em_crow1", 1}, {"Emissions\data\sounds\em_crow2", 1}, {"Emissions\data\sounds\em_crow3", 1}};
		range = 120;
		volume = 1;
	};
};

class CfgSoundSets
{
	class baseCharacter_SoundSet;

	// heard only by the local player, from everywhere (not placed in the world)
	class Emission_SoundSet_Base
	{
		volumeFactor = 1.0;
		frequencyFactor = 1.0;
		spatial = 0;
		doppler = 0;
		loop = 0;
	};
	class Emission_Hum_SoundSet: Emission_SoundSet_Base
	{
		soundShaders[] = {"Emission_Hum_Shader"};
		volumeFactor = 0.5;
		loop = 1;
	};
	class Emission_Roar_SoundSet: Emission_SoundSet_Base
	{
		soundShaders[] = {"Emission_Roar_Shader"};
		loop = 1;
	};
	class Emission_Wave_SoundSet: Emission_SoundSet_Base
	{
		soundShaders[] = {"Emission_Wave_Shader"};
	};
	class Emission_Start_SoundSet: Emission_SoundSet_Base
	{
		soundShaders[] = {"Emission_Start_Shader"};
	};
	// 3D: the vanilla character base gives the distance fade and direction
	class Emission_Crow_SoundSet: baseCharacter_SoundSet
	{
		soundShaders[] = {"Emission_Crow_Shader"};
		volumeFactor = 0.8;
	};
};
