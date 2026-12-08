// $profile:Emissions/settings.json — created with these defaults on the first start.
// Missing fields keep their defaults, so the file can be shortened by hand.
class EmissionSettings
{
	int Version = 2;
	bool Enabled = true;                // false: no emission by schedule (the /emission command still works)

	// ---- schedule: at most one emission per restart, at a random moment ----
	float RestartMinutes = 240;         // how long the server runs between restarts
	float ChancePerRestart = 1.0;       // 1 = every restart, 0.5 = every second one on average
	float EarliestMinute = 20;          // never earlier than this after the start
	float LatestMinutesBeforeRestart = 20; // never later than RestartMinutes minus this
	int MiddleWeight = 2;               // 1 = any moment equally, 2 = more likely near the middle, 3+ = even more
	float TestStartSeconds = 0;         // > 0: start the first emission so many seconds after the server start (testing)

	// ---- phases, seconds ----
	float WarningSeconds = 60;          // crows, hum, the KPK beeps: time to find a roof
	float RiseSeconds = 30;             // the sky reddens, the shaking grows
	float PeakSeconds = 120;            // full strength
	float FadeSeconds = 40;             // dies down
	float TickSeconds = 1.0;            // how often the server checks players during an emission

	// ---- shelter: rays up from the head ----
	float RoofCheckHeight = 30;         // metres up; something solid in between = a roof
	int RoofSideRays = 4;               // slanted rays around the straight one (open walls let the emission in)
	float RoofSideAngle = 35;           // their tilt from vertical, degrees
	int RoofSideRaysNeeded = 3;         // how many of them must hit too
	bool TreesAreShelter = false;       // trees and bushes do not cover

	// ---- what happens outside ----
	float ShockPerSecondRise = 1.0;     // shock damage per second while it rises (grows to this)
	float ShockPerSecondPeak = 3.0;     // ... during the peak
	float MinShockDuring = 40;          // during the emission shock health never drops below this (vanilla knocks out at 25)
	float HealthPerSecondRise = 0.15;   // health damage per second while it rises (grows to this)
	float HealthPerSecondPeak = 0.4;    // ... during the peak
	float FirstWaveSeconds = 6;         // the first blast wave this many seconds into the peak
	float WaveIntervalMin = 15;         // then a wave every so many seconds (random in between)
	float WaveIntervalMax = 35;
	float WaveShock = 25;               // shock of one wave (MinShockDuring still holds)
	float WaveHealth = 5;               // health damage of one wave
	// knockout only AFTER the emission ends: whoever stayed outside long enough rolls this chance once
	float KnockoutChance = 0.5;
	float KnockoutExposedSeconds = 20;  // seconds outside during the rise and the peak needed for the roll
	bool CanKill = false;               // false: health never goes below MinHealth from the emission
	float MinHealth = 10;

	// ---- weather on the server (everybody sees it) ----
	bool ChangeWeather = true;          // dark overcast during the emission, back afterwards
	float WeatherOvercast = 1.0;
	float WeatherFog = 0.15;

	// ---- client look and sound ----
	float EffectsStrength = 1.0;        // post effects multiplier, 0 = off
	float SkyRed = 1.0;                 // how red the picture turns, 0 = not at all
	float ShelterEffects = 0.45;        // under a roof the red and the shaking are weaker (share)
	float ShakeStrength = 1.0;          // camera shaking, 0 = off
	string HumSoundSet = "Emission_Hum_SoundSet";       // the hum, from the warning to the end
	string RumbleSoundSet = "Emission_Rumble_SoundSet"; // rolling thunder, from the rise to the end

	// ---- the brick KPK (mod KPK) beeps while its owner is not safe ----
	string KpkClass = "KPK_Device";     // child classes count too; "" = no beeping
	bool KpkNeedsPower = true;          // only with a charged 9V battery attached
	string KpkBeepSoundSet = "KPK_beep1_SoundSet";
	float KpkBeepIntervalWarning = 2.0; // seconds between beeps in the warning
	float KpkBeepIntervalActive = 0.5;  // ... from the rise on: a steady fast beeping

	bool LogToConsole = true;

	void Clamp()
	{
		RestartMinutes = Math.Max(10, RestartMinutes);
		ChancePerRestart = Math.Clamp(ChancePerRestart, 0, 1);
		EarliestMinute = Math.Max(0, EarliestMinute);
		LatestMinutesBeforeRestart = Math.Max(0, LatestMinutesBeforeRestart);
		MiddleWeight = ClampI(MiddleWeight, 1, 6);
		WarningSeconds = Math.Max(5, WarningSeconds);
		RiseSeconds = Math.Max(1, RiseSeconds);
		PeakSeconds = Math.Max(5, PeakSeconds);
		FadeSeconds = Math.Max(1, FadeSeconds);
		TickSeconds = Math.Clamp(TickSeconds, 0.25, 5);
		RoofCheckHeight = Math.Clamp(RoofCheckHeight, 3, 200);
		RoofSideRays = ClampI(RoofSideRays, 0, 8);
		RoofSideAngle = Math.Clamp(RoofSideAngle, 5, 80);
		RoofSideRaysNeeded = ClampI(RoofSideRaysNeeded, 0, RoofSideRays);
		WaveIntervalMin = Math.Max(3, WaveIntervalMin);
		WaveIntervalMax = Math.Max(WaveIntervalMin, WaveIntervalMax);
		KnockoutChance = Math.Clamp(KnockoutChance, 0, 1);
		KnockoutExposedSeconds = Math.Max(0, KnockoutExposedSeconds);
		MinShockDuring = Math.Clamp(MinShockDuring, 26, 100);
		MinHealth = Math.Clamp(MinHealth, 1, 100);
		WeatherOvercast = Math.Clamp(WeatherOvercast, 0, 1);
		WeatherFog = Math.Clamp(WeatherFog, 0, 1);
		EffectsStrength = Math.Clamp(EffectsStrength, 0, 2);
		SkyRed = Math.Clamp(SkyRed, 0, 2);
		ShelterEffects = Math.Clamp(ShelterEffects, 0, 1);
		ShakeStrength = Math.Clamp(ShakeStrength, 0, 3);
		KpkBeepIntervalWarning = Math.Max(0.2, KpkBeepIntervalWarning);
		KpkBeepIntervalActive = Math.Max(0.2, KpkBeepIntervalActive);
	}

	// The client part, field by field: one long string (the whole json) breaks in a DayZ RPC
	// ("String CORRUPTED"), short ones are fine.
	void WriteClient(ScriptRPC rpc)
	{
		rpc.Write(WarningSeconds);
		rpc.Write(RiseSeconds);
		rpc.Write(PeakSeconds);
		rpc.Write(FadeSeconds);
		rpc.Write(EffectsStrength);
		rpc.Write(SkyRed);
		rpc.Write(ShelterEffects);
		rpc.Write(ShakeStrength);
		rpc.Write(HumSoundSet);
		rpc.Write(RumbleSoundSet);
		rpc.Write(KpkClass);
		rpc.Write(KpkNeedsPower);
		rpc.Write(KpkBeepSoundSet);
		rpc.Write(KpkBeepIntervalWarning);
		rpc.Write(KpkBeepIntervalActive);
	}

	bool ReadClient(ParamsReadContext ctx)
	{
		if (!ctx.Read(WarningSeconds) || !ctx.Read(RiseSeconds) || !ctx.Read(PeakSeconds) || !ctx.Read(FadeSeconds))
			return false;
		if (!ctx.Read(EffectsStrength) || !ctx.Read(SkyRed) || !ctx.Read(ShelterEffects) || !ctx.Read(ShakeStrength))
			return false;
		if (!ctx.Read(HumSoundSet) || !ctx.Read(RumbleSoundSet) || !ctx.Read(KpkClass) || !ctx.Read(KpkNeedsPower) || !ctx.Read(KpkBeepSoundSet))
			return false;
		if (!ctx.Read(KpkBeepIntervalWarning) || !ctx.Read(KpkBeepIntervalActive))
			return false;
		return true;
	}

	// a file of an older version gets the new defaults of the fields whose meaning changed
	void Migrate()
	{
		if (Version < 2)
		{
			EmissionSettings d = new EmissionSettings();
			KnockoutChance = d.KnockoutChance;   // was a per-wave chance, now one roll after the end
			WaveShock = d.WaveShock;
			HealthPerSecondPeak = d.HealthPerSecondPeak;
			KpkBeepIntervalWarning = d.KpkBeepIntervalWarning;
			KpkBeepIntervalActive = d.KpkBeepIntervalActive;
			Print("[Emissions] settings.json: updated to version 2 (knockout after the end, damage, faster KPK beep)");
		}
		Version = 2;
	}

	static int ClampI(int v, int lo, int hi)
	{
		if (v < lo)
			return lo;
		if (v > hi)
			return hi;
		return v;
	}

	float PhaseSeconds(int phase)
	{
		switch (phase)
		{
			case EmissionPhase.WARNING: return WarningSeconds;
			case EmissionPhase.RISING: return RiseSeconds;
			case EmissionPhase.PEAK: return PeakSeconds;
			case EmissionPhase.FADING: return FadeSeconds;
		}
		return 0;
	}

	// ---------------------------------------------------------------- file
	static const string DIR = "$profile:Emissions";
	static const string FILE = "$profile:Emissions/settings.json";

	static ref EmissionSettings s_Instance;

	// On the server: the file. On a client: the copy received from the server (EmissionMsg.CONFIG).
	static EmissionSettings Get()
	{
		if (!s_Instance)
			s_Instance = new EmissionSettings();
		return s_Instance;
	}

	static void SetClientCopy(EmissionSettings s)
	{
		s.Clamp();
		s_Instance = s;
	}

	static EmissionSettings Load()
	{
		if (!FileExist(DIR))
			MakeDirectory(DIR);

		EmissionSettings s = new EmissionSettings();
		string err;
		if (FileExist(FILE))
		{
			if (!JsonFileLoader<EmissionSettings>.LoadFile(FILE, s, err))
			{
				// the broken file is left as it is, so the admin can fix it
				Print("[Emissions] !!! settings.json is broken, defaults are used: " + err);
				s = new EmissionSettings();
				s.Clamp();
			}
			else
			{
				s.Migrate();
				s.Clamp();
				// rewrite: new fields of an update appear in the file
				JsonFileLoader<EmissionSettings>.SaveFile(FILE, s, err);
			}
		}
		else
		{
			JsonFileLoader<EmissionSettings>.SaveFile(FILE, s, err);
			Print("[Emissions] settings.json created");
		}
		s_Instance = s;
		return s;
	}
};
