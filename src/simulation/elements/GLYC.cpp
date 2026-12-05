#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_GLYC()
{
	Identifier = "DEFAULT_PT_GLYC";
	Name = "GLYC";
	Colour = 0xDCE8F2_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.25f;
	AirDrag = 0.03f * CFDS;
	AirLoss = 0.95f;
	Loss = 0.85f;
	Collision = 0.0f;
	Gravity = 0.18f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 10;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 34;

	HeatConduct = 28;
	Description = "Glycerol (C3H8O3). Viscous polyol (1.261 g/cm3); freezes at +17.8C, boils at +290C, nitrates with ACID into nitroglycerin (NITR).";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 290.95f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 563.15f;
	HighTemperatureTransition = PT_GAS;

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
			if (TYP(r) == PT_ACID && sim->rng.chance(1, 15))
			{
				parts[i].temp += 25.0f;
				sim->kill_part(ID(r));
				sim->part_change_type(i, x, y, PT_NITR);
				return 1;
			}
		}
	}
	return 0;
}
