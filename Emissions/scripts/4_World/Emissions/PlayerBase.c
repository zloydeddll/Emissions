modded class PlayerBase
{
	// synchronised: the server decided this player is under a roof (the brick KPK stops beeping,
	// the red and the shaking get weaker). Changes only during an emission, so it costs nothing otherwise.
	protected bool m_EmissionSafe;

	override void Init()
	{
		super.Init();
		RegisterNetSyncVariableBool("m_EmissionSafe");
	}

	bool Emission_IsSafe()
	{
		return m_EmissionSafe;
	}

	// server: marks dirty only on a change
	void Emission_SetSafe(bool safe)
	{
		if (!GetGame().IsServer() || m_EmissionSafe == safe)
			return;
		m_EmissionSafe = safe;
		SetSynchDirty();
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);
		if (rpc_type != EMISSION_RPC)
			return;

		int msg;
		if (!ctx.Read(msg))
			return;

		if (msg == EmissionMsg.HELLO)
		{
			if (!GetGame().IsServer())
				return;
			// a client may speak only for himself (sender is null in offline mode)
			if (sender && (!GetIdentity() || GetIdentity().GetId() != sender.GetId()))
				return;
			Emission_Server.Get().OnHello(this);
			return;
		}

		if (GetGame().IsClient() || !GetGame().IsMultiplayer())
			Emission_Client.Get().OnMessage(this, msg, ctx);
	}
};
