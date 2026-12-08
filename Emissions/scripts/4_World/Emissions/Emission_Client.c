// Client side: everything the player sees and hears. The server sends only the phase changes and the
// blast waves; the timeline inside a phase runs here. Between emissions Update() returns at once.
class Emission_Client
{
	protected static ref Emission_Client s_Instance;

	protected PlayerBase m_HelloPlayer;      // HELLO was sent for this body
	protected int m_Phase = EmissionPhase.IDLE;
	protected float m_PhaseTime;
	protected float m_Time;                  // for the pulse
	protected bool m_Running;                // effects are on (an emission, or it is still fading out)

	protected float m_Red;                   // smoothed values actually shown
	protected float m_Flash;
	protected float m_ShakeTimer;
	protected float m_VolumeTimer;

	protected PPERequester_Emission m_PPE;
	protected EffectSound m_Hum;
	protected EffectSound m_Roar;

	protected ref array<float> m_CrowTimes = new array<float>();   // warning phase time of each caw

	// the brick KPK
	protected float m_BeepTimer;
	protected float m_KpkCheckTimer;
	protected bool m_HasKpk;
	protected ref array<EntityAI> m_Items = new array<EntityAI>();

	static Emission_Client Get()
	{
		if (!s_Instance)
			s_Instance = new Emission_Client();
		return s_Instance;
	}

	static void Destroy()
	{
		if (s_Instance)
			s_Instance.StopEffects();
		s_Instance = null;
	}

	// ---------------------------------------------------------------- network

	void OnMessage(PlayerBase player, int msg, ParamsReadContext ctx)
	{
		if (msg == EmissionMsg.CONFIG)
		{
			string json;
			if (!ctx.Read(json))
				return;
			EmissionSettings s = new EmissionSettings();
			string err;
			JsonSerializer js = new JsonSerializer();
			if (js.ReadFromString(s, json, err))
				EmissionSettings.SetClientCopy(s);
			return;
		}

		if (msg == EmissionMsg.STATE)
		{
			int phase;
			float time;
			if (!ctx.Read(phase) || !ctx.Read(time))
				return;
			OnState(phase, time);
			return;
		}

		if (msg == EmissionMsg.WAVE)
			OnWave();
	}

	protected void OnState(int phase, float time)
	{
		int old = m_Phase;
		m_Phase = phase;
		m_PhaseTime = time;
		if (phase == EmissionPhase.IDLE)
			return;     // Update() fades the effects out and stops them

		m_Running = true;
		if (phase == EmissionPhase.WARNING && old == EmissionPhase.IDLE)
		{
			EmissionSettings s = EmissionSettings.Get();
			// a distant boom and the crows, only for those who saw the beginning
			if (time < 5)
				Play2D(s.StartSoundSet, 1.0);
			m_CrowTimes.Clear();
			float window = Math.Min(30, s.WarningSeconds * 0.6);
			for (int i = 0; i < s.CrowsCount; i++)
			{
				float at = Math.RandomFloatInclusive(1, window);
				if (at > time)
					m_CrowTimes.Insert(at);
			}
		}
	}

	protected void OnWave()
	{
		m_Flash = 1;
		EmissionSettings s = EmissionSettings.Get();
		Play2D(s.WaveSoundSet, 1.0);
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (!player)
			return;
		float k = 1;
		if (player.Emission_IsSafe())
			k = s.ShelterEffects;
		Shake(player, 1.0 * k * s.ShakeStrength);
		if (!player.Emission_IsSafe())
			player.SpawnShockEffect(1.0);
	}

	// ---------------------------------------------------------------- frame

	void Update(float dt)
	{
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (player && player != m_HelloPlayer && player.IsAlive())
		{
			m_HelloPlayer = player;
			ScriptRPC rpc = EmissionUtil.Begin(EmissionMsg.HELLO);
			rpc.Send(player, EMISSION_RPC, true, null);
		}

		if (!m_Running)
			return;

		EmissionSettings s = EmissionSettings.Get();
		m_Time += dt;
		m_PhaseTime += dt;
		float len = s.PhaseSeconds(m_Phase);
		float k = 0;
		if (len > 0)
			k = Math.Clamp(m_PhaseTime / len, 0, 1);

		// targets of this moment
		float red = 0;
		float hum = 0;
		float roar = 0;
		float shake = 0;
		switch (m_Phase)
		{
			case EmissionPhase.WARNING:
				hum = 0.3 + 0.4 * k;
				red = 0.12 * k * k;
				break;
			case EmissionPhase.RISING:
				hum = 0.7 + 0.3 * k;
				roar = 0.8 * k;
				red = 0.12 + 0.88 * k;
				shake = 0.35 * k;
				break;
			case EmissionPhase.PEAK:
				hum = 1;
				roar = 0.85 + 0.15 * Math.Sin(m_Time * 0.7);
				red = 1;
				shake = 0.35 + 0.1 * Math.Sin(m_Time * 1.3);
				break;
			case EmissionPhase.FADING:
				hum = 1 - k;
				roar = 0.8 * (1 - k) * (1 - k);
				red = 1 - k;
				shake = 0.3 * (1 - k) * (1 - k);
				break;
		}

		bool safe = player && player.Emission_IsSafe();
		if (safe)
		{
			red *= s.ShelterEffects;
			shake *= s.ShelterEffects;
		}

		// smooth: the red follows in about a second (going inside / outside does not snap)
		m_Red += (red - m_Red) * Math.Clamp(dt * 1.5, 0, 1);
		m_Flash = Math.Max(0, m_Flash - dt * 0.8);

		UpdatePPE(s, m_Red * s.SkyRed, 0.5 + 0.5 * Math.Sin(m_Time * 2.0), m_Flash);
		UpdateSounds(s, hum, roar, dt);

		if (player && player.IsAlive())
		{
			UpdateCrows(s, player);

			m_ShakeTimer -= dt;
			if (shake > 0.01 && m_ShakeTimer <= 0)
			{
				m_ShakeTimer = 0.4;
				Shake(player, shake * s.ShakeStrength);
			}

			UpdateKpk(s, player, safe, dt);
		}

		// the emission is over and everything has faded: switch off
		if (m_Phase == EmissionPhase.IDLE && m_Red < 0.01 && m_Flash <= 0)
			StopEffects();
	}

	protected void UpdatePPE(EmissionSettings s, float red, float pulse, float flash)
	{
		if (s.EffectsStrength <= 0)
		{
			if (m_PPE)
				m_PPE.Stop();
			return;
		}
		if (!m_PPE)
			Class.CastTo(m_PPE, PPERequesterBank.GetRequester(PPERequester_Emission));
		if (!m_PPE)
			return;
		if (!m_PPE.IsRequesterRunning())
			m_PPE.Start();
		m_PPE.SetValues(red * s.EffectsStrength, pulse, flash * s.EffectsStrength);
	}

	protected void UpdateSounds(EmissionSettings s, float hum, float roar, float dt)
	{
		// the volume is set four times a second, not every frame
		m_VolumeTimer -= dt;
		if (m_VolumeTimer > 0)
			return;
		m_VolumeTimer = 0.25;
		m_Hum = Loop(m_Hum, s.HumSoundSet, hum);
		m_Roar = Loop(m_Roar, s.RoarSoundSet, roar);
	}

	// starts a looped 2D sound when needed, sets its volume, stops it at zero
	protected EffectSound Loop(EffectSound snd, string soundSet, float volume)
	{
		if (volume <= 0.01)
		{
			if (snd)
			{
				snd.SetSoundAutodestroy(true);
				snd.SoundStop();
			}
			return null;
		}
		if (!snd && soundSet != "")
			snd = SEffectManager.PlaySound(soundSet, GetGame().GetCurrentCameraPosition(), 1.0, 1.0, true);
		if (snd)
			snd.SetSoundVolume(volume);
		return snd;
	}

	protected void UpdateCrows(EmissionSettings s, PlayerBase player)
	{
		if (m_Phase != EmissionPhase.WARNING || m_CrowTimes.Count() == 0 || s.CrowSoundSet == "")
			return;
		for (int i = m_CrowTimes.Count() - 1; i >= 0; i--)
		{
			if (m_PhaseTime < m_CrowTimes[i])
				continue;
			m_CrowTimes.Remove(i);
			// somewhere up in the trees around
			float a = Math.RandomFloat(0, Math.PI2);
			float d = Math.RandomFloatInclusive(20, 60);
			vector pos = player.GetPosition() + Vector(Math.Sin(a) * d, Math.RandomFloatInclusive(6, 15), Math.Cos(a) * d);
			EffectSound crow = SEffectManager.PlaySound(s.CrowSoundSet, pos);
			if (crow)
				crow.SetSoundAutodestroy(true);
		}
	}

	// the brick beeps softly while its owner is not under a roof; silent once the server says "safe"
	protected void UpdateKpk(EmissionSettings s, PlayerBase player, bool safe, float dt)
	{
		if (s.KpkClass == "" || s.KpkBeepSoundSet == "" || m_Phase == EmissionPhase.IDLE)
			return;

		m_KpkCheckTimer -= dt;
		if (m_KpkCheckTimer <= 0)
		{
			m_KpkCheckTimer = 2.0;     // the inventory is looked through every 2 s, not every frame
			m_HasKpk = FindKpk(s, player);
		}

		m_BeepTimer -= dt;
		if (safe || !m_HasKpk || m_BeepTimer > 0)
			return;
		if (m_Phase == EmissionPhase.WARNING)
			m_BeepTimer = s.KpkBeepIntervalWarning;
		else
			m_BeepTimer = s.KpkBeepIntervalActive;
		Play2D(s.KpkBeepSoundSet, 1.0);
	}

	protected bool FindKpk(EmissionSettings s, PlayerBase player)
	{
		m_Items.Clear();
		player.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, m_Items);
		foreach (EntityAI item : m_Items)
		{
			if (!item || item == player || !item.IsKindOf(s.KpkClass) || item.IsRuined())
				continue;
			if (s.KpkNeedsPower)
			{
				ComponentEnergyManager em = item.GetCompEM();
				if (em && !em.CanWork())
					continue;
			}
			return true;
		}
		return false;
	}

	// ---------------------------------------------------------------- helpers

	protected void Shake(PlayerBase player, float strength)
	{
		if (strength <= 0.01)
			return;
		DayZPlayerCameraBase cam = DayZPlayerCameraBase.Cast(player.GetCurrentCamera());
		if (cam)
			cam.SpawnCameraShake(Math.Clamp(strength, 0, 3), 2, 5, 6);
	}

	protected void Play2D(string soundSet, float volume)
	{
		if (soundSet == "")
			return;
		EffectSound snd = SEffectManager.PlaySound(soundSet, GetGame().GetCurrentCameraPosition());
		if (!snd)
			return;
		snd.SetSoundVolume(volume);
		snd.SetSoundAutodestroy(true);
	}

	protected void StopEffects()
	{
		m_Running = false;
		m_Red = 0;
		m_Flash = 0;
		m_CrowTimes.Clear();
		if (m_PPE)
			m_PPE.Stop();
		m_Hum = Loop(m_Hum, "", 0);
		m_Roar = Loop(m_Roar, "", 0);
	}
};
