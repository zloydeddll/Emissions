class CfgPatches
{
	class Emissions
	{
		units[] = {};
		weapons[] = {};
		requiredVersion = 0.1;
		// VPPAdminTools is a hard dependency: the chat command /emission and its permission.
		// KPK is NOT required: the brick beeps only when the KPK mod is loaded (found by class name).
		requiredAddons[] = {"DZ_Data", "DZ_Scripts", "DZM_VPPAdminToolsScripts"};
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

// The only sound of the mod: the hum (source/gen_sounds.py). The KPK beep comes from the KPK mod.
// The sound set name can be replaced in settings.json (HumSoundSet).
class CfgSoundShaders
{
	class Emission_Hum_Shader
	{
		samples[] = {{"Emissions\data\sounds\em_hum", 1}};
		range = 60;
		volume = 1;
	};
};

class CfgSoundSets
{
	// heard only by the local player, from everywhere (not placed in the world)
	class Emission_Hum_SoundSet
	{
		soundShaders[] = {"Emission_Hum_Shader"};
		volumeFactor = 0.5;
		frequencyFactor = 1.0;
		spatial = 0;
		doppler = 0;
		loop = 1;
	};
};
