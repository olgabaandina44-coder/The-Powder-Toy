#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_AMMO()
{
	Identifier = "DEFAULT_PT_AMMO";
	Name = "AMMO";
	Colour = 0xA8E6CF_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.65f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.09f;
	Diffusion = 0.00f;
	HotAir = -0.002f * CFDS;
	Falldown = 2;

	Flammable = 15;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 21;

	HeatConduct = 55;
	Description = "Liquid Ammonia (NH3). Cryogenic alkaline refrigerant (0.682 g/cm3); boils at -33.3C, neutralizes ACID into salt and water.";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 195.42f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 239.81f;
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
			if (TYP(r) == PT_ACID && sim->rng.chance(1, 6))
			{
				parts[i].temp += 35.0f;
				sim->part_change_type(ID(r), x + rx, y + ry, PT_WATR);
				sim->part_change_type(i, x, y, PT_SALT);
				return 1;
			}
		}
	}
	return 0;
}
