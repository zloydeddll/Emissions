// One RPC id for the whole mod; the first int of every message says what it is.
const int EMISSION_RPC = 0x454D4931;

class EmissionMsg
{
	// client -> server
	static const int HELLO = 1;     // the client's player is ready: send it the config and the state
	// server -> client
	static const int CONFIG = 10;   // client part of the settings (json)
	static const int STATE = 11;    // int phase, float seconds already spent in it
	static const int WAVE = 12;     // one blast wave of the peak: flash, bang, strong shake
};

// Phases of one emission. The server sends only the changes; clients run the timeline themselves.
class EmissionPhase
{
	static const int IDLE = 0;
	static const int WARNING = 1;   // crows, a hum, the brick KPK beeps
	static const int RISING = 2;    // the sky reddens, the shaking starts, shock outside begins
	static const int PEAK = 3;      // full strength, blast waves (knockouts outside)
	static const int FADING = 4;    // dies down

	static string Name(int phase)
	{
		switch (phase)
		{
			case WARNING: return "warning";
			case RISING: return "rising";
			case PEAK: return "peak";
			case FADING: return "fading";
		}
		return "idle";
	}
};

class EmissionUtil
{
	// a new message with its type already written
	static ScriptRPC Begin(int msg)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(msg);
		return rpc;
	}
};
