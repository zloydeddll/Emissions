modded class MissionGameplay
{
	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		// returns at once between emissions
		Emission_Client.Get().Update(timeslice);
	}

	override void OnMissionFinish()
	{
		Emission_Client.Destroy();
		super.OnMissionFinish();
	}
};
