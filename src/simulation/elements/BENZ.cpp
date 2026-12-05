#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_BENZ()
{
	Identifier = "DEFAULT_PT_BENZ";
	Name = "BENZ";
	Colour = 0xF5E6AB_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.6f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.1f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 130;
	Explosive = 1;
	Meltable = 0;
	Hardness = 20;

	Weight = 26;

	HeatConduct = 32;
	Description = "Benzene (C6H6). Toxic aromatic hydrocarbon (0.876 g/cm3); freezes at +5.5C, boils at +80.1C, burns with heavy soot.";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 278.68f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 353.25f;
	HighTemperatureTransition = PT_SMKE;

	Update = &update;
}

static int update(UPDATE_FUNC_ARGS)
{
	for (int ry = -1; ry <= 1; ry++)
	{
		for (int rx = -1; rx <= 1; rx++)
		{
			if (!rx && !ry)
				continue;
			int r = pmap[y + ry][x + rx];
			if (!r)
				continue;
			int rt = TYP(r);
			if ((rt == PT_STKM || rt == PT_STKM2 || rt == PT_FIGH) && sim->rng.chance(1, 12))
			{
				parts[ID(r)].life = std::max(0, parts[ID(r)].life - 3);
			}
		}
	}
	return 0;
}
