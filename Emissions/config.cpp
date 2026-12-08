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

// Sounds: the hum (source/gen_sounds.py) and the rumble (source/make_rumble.py). The KPK beep comes from
// the KPK mod. Sound set names can be replaced in settings.json (HumSoundSet, RumbleSoundSet).
class CfgSoundShaders
{
	class Emission_Hum_Shader
	{
		samples[] = {{"Emissions\data\sounds\em_hum", 1}};
		range = 60;
		volume = 1;
	};
	// made from CC0 thunder recordings, see source/rumble_src/LICENSES.md
	class Emission_Rumble_Shader
	{
		samples[] = {{"Emissions\data\sounds\em_rumble", 1}};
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
	// the rolling thunder of the emission itself (from the rise to the fading)
	class Emission_Rumble_SoundSet
	{
		soundShaders[] = {"Emission_Rumble_Shader"};
		volumeFactor = 1.0;
		frequencyFactor = 1.0;
		spatial = 0;
		doppler = 0;
		loop = 1;
	};
};
