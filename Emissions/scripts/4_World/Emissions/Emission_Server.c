// Server side: the schedule, the phases, the shelter check and what the emission does to players outside.
// Network: only phase changes and blast waves are sent (a few messages per emission), plus one
// synchronised bool per player (under a roof or not) that changes only during an emission.
// Between emissions the tick does one comparison and nothing else.
class Emission_Server
{
	protected static ref Emission_Server s_Instance;

	protected ref EmissionSettings m_Settings;
	protected bool m_Running;
	protected float m_Now;               // seconds since the start
	protected float m_ScheduledAt = -1;  // server time of the next scheduled emission, -1 = none
	protected int m_Phase = EmissionPhase.IDLE;
	protected float m_PhaseTime;         // seconds spent in the current phase
	protected float m_NextWaveAt;        // phase time of the next blast wave (peak only)
	protected int m_WaveCount;

	// weather before the emission, given back afterwards
	protected float m_OldOvercast;
	protected float m_OldFog;
	protected bool m_WeatherChanged;

	// reused by the ray checks (no allocation per ray)
	protected ref set<Object> m_RayHits = new set<Object>();
	protected ref array<Man> m_Players = new array<Man>();
	// seconds each player (by id) spent outside during the rise and the peak
	protected ref map<string, float> m_Exposed = new map<string, float>();

	static Emission_Server Get()
	{
		if (!s_Instance)
			s_Instance = new Emission_Server();
		return s_Instance;
	}

	void Start()
	{
		if (m_Running)
			return;
		m_Running = true;
		m_Settings = EmissionSettings.Load();
		Schedule();
		GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(Tick, m_Settings.TickSeconds * 1000, true);
	}

	void Stop()
	{
		if (!m_Running)
			return;
		GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).Remove(Tick);
		m_Running = false;
	}

	EmissionSettings GetSettings()
	{
		return m_Settings;
	}

	bool IsActive()
	{
		return m_Phase != EmissionPhase.IDLE;
	}

	int GetPhase()
	{
		return m_Phase;
	}

	// seconds until the scheduled emission, -1 = none this restart
	float SecondsToScheduled()
	{
		if (m_ScheduledAt < 0)
			return -1;
		return Math.Max(0, m_ScheduledAt - m_Now);
	}

	// ---------------------------------------------------------------- schedule

	// one random moment for this restart, more likely near the middle of the allowed window
	protected void Schedule()
	{
		m_ScheduledAt = -1;
		if (m_Settings.TestStartSeconds > 0)
		{
			m_ScheduledAt = m_Settings.TestStartSeconds;
			Log("test start in " + m_Settings.TestStartSeconds.ToString() + " s");
			return;
		}
		if (!m_Settings.Enabled)
		{
			Log("disabled in settings.json, nothing scheduled");
			return;
		}
		if (Math.RandomFloat01() >= m_Settings.ChancePerRestart)
		{
			Log("no emission this restart (ChancePerRestart)");
			return;
		}

		float from = m_Settings.EarliestMinute * 60;
		// the whole emission must end before the restart
		float total = m_Settings.WarningSeconds + m_Settings.RiseSeconds + m_Settings.PeakSeconds + m_Settings.FadeSeconds;
		float to = (m_Settings.RestartMinutes - m_Settings.LatestMinutesBeforeRestart) * 60 - total;
		if (to < from)
			to = from;

		// the mean of N uniform numbers: 1 = flat, 2 = a triangle peaking in the middle, more = narrower
		float k = 0;
		for (int i = 0; i < m_Settings.MiddleWeight; i++)
			k += Math.RandomFloat01();
		k /= m_Settings.MiddleWeight;

		m_ScheduledAt = from + (to - from) * k;
		float minute = m_ScheduledAt / 60;
		Log("scheduled at minute " + minute.ToString());
	}

	// ---------------------------------------------------------------- tick

	protected void Tick()
	{
		float dt = m_Settings.TickSeconds;
		m_Now += dt;

		if (m_Phase == EmissionPhase.IDLE)
		{
			if (m_ScheduledAt >= 0 && m_Now >= m_ScheduledAt)
			{
				m_ScheduledAt = -1;
				Begin();
			}
			return;
		}

		// a manual emission covered the scheduled moment: that one counts as done
		if (m_ScheduledAt >= 0 && m_Now >= m_ScheduledAt)
			m_ScheduledAt = -1;

		m_PhaseTime += dt;
		UpdatePlayers(dt);

		if (m_PhaseTime >= m_Settings.PhaseSeconds(m_Phase))
		{
			if (m_Phase == EmissionPhase.FADING)
				Finish(true);
			else
				SetPhase(m_Phase + 1);
		}
	}

	// starts an emission now (also the /emission start command); false if one is already running
	bool Begin()
	{
		if (m_Phase != EmissionPhase.IDLE)
			return false;
		Log("emission begins");
		SetPhase(EmissionPhase.WARNING);
		WeatherIn();
		return true;
	}

	// ends at once (the /emission kill command, no knockouts) or after the fading (natural = true)
	void Finish(bool natural = false)
	{
		if (m_Phase == EmissionPhase.IDLE)
			return;
		if (natural)
			KnockoutAfter();
		m_Exposed.Clear();
		Log("emission ends, waves: " + m_WaveCount.ToString());
		WeatherOut();
		SetPhase(EmissionPhase.IDLE);

		// everybody is "not safe" again, so the flag stays quiet until the next emission
		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (p)
				p.Emission_SetSafe(false);
		}
	}

	// the /emission peak command: no warning
	void SkipToRise()
	{
		if (m_Phase == EmissionPhase.WARNING)
			SetPhase(EmissionPhase.RISING);
	}

	// skip to the fading (the /emission stop command when it should die down softly)
	void FadeOut()
	{
		if (m_Phase != EmissionPhase.IDLE && m_Phase != EmissionPhase.FADING)
			SetPhase(EmissionPhase.FADING);
	}

	protected void SetPhase(int phase)
	{
		m_Phase = phase;
		m_PhaseTime = 0;
		if (phase == EmissionPhase.WARNING)
		{
			m_WaveCount = 0;
			m_Exposed.Clear();
		}
		if (phase == EmissionPhase.PEAK)
			m_NextWaveAt = m_Settings.FirstWaveSeconds;
		if (phase != EmissionPhase.IDLE)
			Log("phase: " + EmissionPhase.Name(phase));
		BroadcastState();
	}

	// ---------------------------------------------------------------- players

	protected void UpdatePlayers(float dt)
	{
		bool wave = false;
		if (m_Phase == EmissionPhase.PEAK && m_PhaseTime >= m_NextWaveAt)
		{
			wave = true;
			m_WaveCount++;
			m_NextWaveAt = m_PhaseTime + Math.RandomFloatInclusive(m_Settings.WaveIntervalMin, m_Settings.WaveIntervalMax);
			BroadcastWave();
		}

		// shock and damage grow through the rise, full at the peak, gone in the fading
		float shockRate = 0;
		float healthRate = 0;
		if (m_Phase == EmissionPhase.RISING)
		{
			float k = Math.Clamp(m_PhaseTime / m_Settings.RiseSeconds, 0, 1);
			shockRate = m_Settings.ShockPerSecondRise * k;
			healthRate = m_Settings.HealthPerSecondRise * k;
		}
		else if (m_Phase == EmissionPhase.PEAK)
		{
			shockRate = m_Settings.ShockPerSecondPeak;
			healthRate = m_Settings.HealthPerSecondPeak;
		}
		bool exposing = m_Phase == EmissionPhase.RISING || m_Phase == EmissionPhase.PEAK;

		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (!p || !p.IsAlive())
				continue;

			bool safe = IsSheltered(p);
			p.Emission_SetSafe(safe);
			if (safe)
				continue;

			if (exposing && p.GetIdentity())
			{
				string id = p.GetIdentity().GetId();
				m_Exposed.Set(id, m_Exposed.Get(id) + dt);
			}

			float shock = shockRate * dt;
			float dmg = healthRate * dt;
			if (wave)
			{
				shock += m_Settings.WaveShock;
				dmg += m_Settings.WaveHealth;
			}
			// no knockout during the emission: the shock stops at MinShockDuring
			if (shock > 0)
			{
				float cur = p.GetHealth("", "Shock");
				shock = Math.Min(shock, cur - m_Settings.MinShockDuring);
				if (shock > 0)
					p.AddHealth("", "Shock", -shock);
			}
			if (dmg > 0)
				Hurt(p, dmg);
		}
	}

	// after the end: whoever stayed outside long enough may fall unconscious (one roll each)
	protected void KnockoutAfter()
	{
		if (m_Settings.KnockoutChance <= 0)
			return;
		int count = 0;
		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (!p || !p.IsAlive() || !p.GetIdentity())
				continue;
			if (m_Exposed.Get(p.GetIdentity().GetId()) < m_Settings.KnockoutExposedSeconds)
				continue;
			if (Math.RandomFloat01() >= m_Settings.KnockoutChance)
				continue;
			p.SetHealth("", "Shock", 0);
			count++;
		}
		Log("knocked out after the end: " + count.ToString());
	}

	protected void Hurt(PlayerBase p, float dmg)
	{
		if (!m_Settings.CanKill)
		{
			float hp = p.GetHealth("", "Health");
			dmg = Math.Min(dmg, hp - m_Settings.MinHealth);
			if (dmg <= 0)
				return;
		}
		p.AddHealth("", "Health", -dmg);
	}

	// Under a roof: the straight ray up from the head hits something solid, and so do enough of the
	// slanted ones (a bus stop or a lone wall is not enough). Trees and bushes do not count by default.
	bool IsSheltered(PlayerBase p)
	{
		vector head = p.GetBonePositionWS(p.GetBoneIndexByName("Head"));
		if (head == vector.Zero)
			head = p.GetPosition() + "0 1.5 0";
		head = head + "0 0.25 0";   // above the head and what is held up

		float h = m_Settings.RoofCheckHeight;
		if (!RayHitsCover(head, head + Vector(0, h, 0), p))
			return false;

		int rays = m_Settings.RoofSideRays;
		int need = m_Settings.RoofSideRaysNeeded;
		if (rays <= 0 || need <= 0)
			return true;

		float tilt = m_Settings.RoofSideAngle * Math.DEG2RAD;
		float side = Math.Tan(tilt) * h;
		vector ori = p.GetOrientation();
		float yaw0 = ori[0] * Math.DEG2RAD;
		int hits = 0;
		for (int i = 0; i < rays; i++)
		{
			float a = yaw0 + Math.PI2 * i / rays;
			vector to = head + Vector(Math.Sin(a) * side, h, Math.Cos(a) * side);
			if (RayHitsCover(head, to, p))
			{
				hits++;
				if (hits >= need)
					return true;
			}
			else if (rays - i - 1 < need - hits)
			{
				return false;   // cannot reach the count any more
			}
		}
		return hits >= need;
	}

	// ground (an overhang, a cave) or an object that is not a tree, bush or a living being
	protected bool RayHitsCover(vector from, vector to, PlayerBase p)
	{
		vector dir = vector.Direction(from, to);
		dir.Normalize();
		vector cur = from;
		for (int i = 0; i < 4; i++)
		{
			vector contact;
			vector normal;
			int component;
			m_RayHits.Clear();
			if (!DayZPhysics.RaycastRV(cur, to, contact, normal, component, m_RayHits, null, p, true, false, ObjIntersectGeom))
				return false;
			if (m_RayHits.Count() == 0)
				return true;    // the terrain itself
			Object o = m_RayHits.Get(0);
			bool passThrough = !o || o.IsInherited(Man) || o.IsInherited(DayZCreature);
			if (!passThrough && !m_Settings.TreesAreShelter && (o.IsTree() || o.IsBush()))
				passThrough = true;
			if (!passThrough)
				return true;
			cur = contact + dir * 0.3;
			if (vector.Distance(cur, from) >= vector.Distance(to, from))
				return false;
		}
		return false;
	}

	// ---------------------------------------------------------------- weather

	protected void WeatherIn()
	{
		if (!m_Settings.ChangeWeather)
			return;
		Weather w = GetGame().GetWeather();
		if (!w)
			return;
		m_OldOvercast = w.GetOvercast().GetActual();
		m_OldFog = w.GetFog().GetActual();
		m_WeatherChanged = true;
		float total = m_Settings.WarningSeconds + m_Settings.RiseSeconds + m_Settings.PeakSeconds + m_Settings.FadeSeconds;
		// darkens through the warning and the rise, then holds until the fading
		float change = m_Settings.WarningSeconds + m_Settings.RiseSeconds;
		w.GetOvercast().Set(Math.Max(m_OldOvercast, m_Settings.WeatherOvercast), change, total);
		w.GetFog().Set(Math.Max(m_OldFog, m_Settings.WeatherFog), change, total);
	}

	protected void WeatherOut()
	{
		if (!m_WeatherChanged)
			return;
		m_WeatherChanged = false;
		Weather w = GetGame().GetWeather();
		if (!w)
			return;
		// back to what it was; after that the game's own weather takes over again
		w.GetOvercast().Set(m_OldOvercast, m_Settings.FadeSeconds + 30, 120);
		w.GetFog().Set(m_OldFog, m_Settings.FadeSeconds + 30, 120);
	}

	// ---------------------------------------------------------------- network

	void OnHello(PlayerBase player)
	{
		if (!player || !player.GetIdentity())
			return;
		SendConfig(player);
		SendState(player);
	}

	protected void SendConfig(PlayerBase player)
	{
		string json;
		JsonSerializer js = new JsonSerializer();
		js.WriteToString(m_Settings, false, json);
		ScriptRPC rpc = EmissionUtil.Begin(EmissionMsg.CONFIG);
		rpc.Write(json);
		rpc.Send(player, EMISSION_RPC, true, player.GetIdentity());
	}

	protected void SendState(PlayerBase player)
	{
		ScriptRPC rpc = EmissionUtil.Begin(EmissionMsg.STATE);
		rpc.Write(m_Phase);
		rpc.Write(m_PhaseTime);
		rpc.Send(player, EMISSION_RPC, true, player.GetIdentity());
	}

	protected void BroadcastState()
	{
		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (p && p.GetIdentity())
				SendState(p);
		}
	}

	protected void BroadcastWave()
	{
		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (!p || !p.GetIdentity())
				continue;
			ScriptRPC rpc = EmissionUtil.Begin(EmissionMsg.WAVE);
			rpc.Send(p, EMISSION_RPC, true, p.GetIdentity());
		}
	}

	// /emission reload: new settings for the server and every client
	void Reload()
	{
		float oldTick = m_Settings.TickSeconds;
		m_Settings = EmissionSettings.Load();
		if (oldTick != m_Settings.TickSeconds)
		{
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).Remove(Tick);
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(Tick, m_Settings.TickSeconds * 1000, true);
		}
		RefreshPlayers();
		foreach (Man m : m_Players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (p && p.GetIdentity())
				SendConfig(p);
		}
	}

	protected void RefreshPlayers()
	{
		m_Players.Clear();
		GetGame().GetPlayers(m_Players);
	}

	protected void Log(string text)
	{
		if (m_Settings && m_Settings.LogToConsole)
			Print("[Emissions] " + text);
	}
};
