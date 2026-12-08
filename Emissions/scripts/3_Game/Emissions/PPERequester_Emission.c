// Post effects of the emission on the local player. Driven by Emission_Client (only while an emission runs):
//  red    0..1  the picture turns red (the sky most of all, it is the brightest part)
//  pulse  0..1  slow throbbing of the light at the peak
//  flash  0..1  a blast wave: a bright red burst with blur and colour fringes, fades by itself
// Own priority layer 871 (PsiZone uses 870).
class PPERequester_Emission extends PPERequester_GameplayBase
{
	static const int LAYER = 871;

	protected float m_Red;
	protected float m_Pulse;
	protected float m_Flash;

	void SetValues(float red, float pulse, float flash)
	{
		m_Red = Math.Clamp(red, 0, 2);
		m_Pulse = Math.Clamp(pulse, 0, 1);
		m_Flash = Math.Clamp(flash, 0, 1);
		Apply();
	}

	protected void Apply()
	{
		// colour multiplier per channel: green and blue go far down, red goes up; the flash lifts red more
		float r = 1 + 0.2 * m_Red + 0.25 * m_Flash;
		float g = 1 - 0.80 * m_Red - 0.08 * m_Pulse * m_Red;
		float b = 1 - 0.90 * m_Red - 0.06 * m_Pulse * m_Red;
		g = Math.Clamp(g, 0.1, 1);
		b = Math.Clamp(b, 0.06, 1);
		SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_COLORIZATIONCOLOR, {r, g, b, 0.0}, LAYER, PPOperators.MULTIPLICATIVE);

		float ab = 0.15 * m_Red * m_Pulse + 0.7 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERX, false, ab, LAYER, PPOperators.ADD);
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERY, false, ab, LAYER, PPOperators.ADD);

		float blur = 0.6 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.GaussFilter, PPEGaussFilter.PARAM_INTENSITY, false, blur, LAYER, PPOperators.ADD);
	}

	override protected void OnStop(Param par = null)
	{
		m_Red = 0;
		m_Pulse = 0;
		m_Flash = 0;
		super.OnStop(par);
	}
};

modded class PPERequesterRegistrations
{
	void PPERequesterRegistrations()
	{
		PPERequesterBank.RegisterRequester(PPERequester_Emission);
	}
};
