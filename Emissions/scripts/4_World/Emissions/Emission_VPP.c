/*
	VPPAdminTools: the chat command /emission (VPP admin menu -> Permissions: Emissions:Manage).

	/emission start       start an emission now (warning first, as usual)
	/emission peak        start right at the rise (no warning; for testing the effects)
	/emission stop        let it die down now (fading)
	/emission kill        end it at once, no fading
	/emission status      phase, and when the scheduled one comes
	/emission safe        am I under a roof right now (the same check as during an emission)
	/emission reload      re-read settings.json (sent to every client too)
	VPP splits arguments by commas; spaces work as well.
*/
class EmissionVPP
{
	const static string PERM_MANAGE = "Emissions:Manage";

	static void Say(PlayerBase player, string text)
	{
		if (!player || !player.GetIdentity())
			return;
		GetGame().RPCSingleParam(player, ERPCs.RPC_USER_ACTION_MESSAGE, new Param1<string>("[Выброс] " + text), true, player.GetIdentity());
	}
};

modded class ChatCommandManager
{
	override void OnInit()
	{
		super.OnInit();
		// the ChatCommand constructor registers the permission itself
		AddChatCommand(new EmissionChatModule("/emission", 0, EmissionVPP.PERM_MANAGE));
	}
};

class EmissionChatModule extends ChatCommand
{
	override void ExecuteCommand(PlayerBase caller, array<Man> targets, array<string> args)
	{
		if (!caller)
			return;

		string cmd = "";
		if (args)
		{
			foreach (string a : args)
			{
				string line = a;
				line.Replace(",", " ");
				line = line.Trim();
				if (line == "")
					continue;
				array<string> parts = new array<string>();
				line.Split(" ", parts);
				if (parts.Count() > 0)
				{
					cmd = parts[0];
					break;
				}
			}
		}
		cmd.ToLower();

		Emission_Server srv = Emission_Server.Get();
		switch (cmd)
		{
			case "start":
				if (srv.Begin())
					EmissionVPP.Say(caller, "выброс начался");
				else
					EmissionVPP.Say(caller, "выброс уже идёт");
				return;
			case "peak":
				if (!srv.Begin())
				{
					EmissionVPP.Say(caller, "выброс уже идёт");
					return;
				}
				srv.SkipToRise();
				EmissionVPP.Say(caller, "выброс начался сразу с нарастания");
				return;
			case "stop":
				if (!srv.IsActive())
				{
					EmissionVPP.Say(caller, "выброса сейчас нет");
					return;
				}
				srv.FadeOut();
				EmissionVPP.Say(caller, "выброс затихает");
				return;
			case "kill":
				srv.Finish();
				EmissionVPP.Say(caller, "выброс остановлен");
				return;
			case "status":
				Status(caller, srv);
				return;
			case "safe":
				if (srv.IsSheltered(caller))
					EmissionVPP.Say(caller, "вы в укрытии");
				else
					EmissionVPP.Say(caller, "вы НЕ в укрытии");
				return;
			case "reload":
				srv.Reload();
				EmissionVPP.Say(caller, "settings.json перечитан");
				return;
		}
		EmissionVPP.Say(caller, "/emission start | peak | stop | kill | status | safe | reload");
	}

	protected void Status(PlayerBase caller, Emission_Server srv)
	{
		string text;
		if (srv.IsActive())
			text = "идёт, фаза: " + EmissionPhase.Name(srv.GetPhase());
		else
			text = "сейчас нет";
		float left = srv.SecondsToScheduled();
		if (left >= 0)
		{
			float mins = Math.Round(left / 60);
			text += "; следующий по расписанию через " + mins.ToString() + " мин";
		}
		else
			text += "; по расписанию в этот рестарт больше не будет";
		EmissionVPP.Say(caller, text);
	}
};
