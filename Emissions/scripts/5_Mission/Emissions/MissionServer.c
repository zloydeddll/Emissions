modded class MissionServer
{
	override void OnInit()
	{
		super.OnInit();
		Emission_Server.Get().Start();
	}

	override void OnMissionFinish()
	{
		Emission_Server.Get().Stop();
		super.OnMissionFinish();
	}
};
