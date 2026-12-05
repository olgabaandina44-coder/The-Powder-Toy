#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_H2O2()
{
	Identifier = "DEFAULT_PT_H2O2";
	Name = "H2O2";
	Colour = 0x70B8FF_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.55f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.12f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 0;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 36;

	HeatConduct = 40;
	Description = "Hydrogen Peroxide (H2O2). Concentrated oxidizer (1.45 g/cm3); decomposes exothermically into water and O2 on metal catalysts.";

	Properties = TYPE_LIQUID | PROP_CONDUCTS | PROP_LIFE_DEC;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 272.72f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 423.35f;
	HighTemperatureTransition = PT_WTRV;

	Update = &update;
}

static int update(UPDATE_FUNC_ARGS)
{
	if (parts[i].temp > 345.0f && sim->rng.chance(1, 15))
	{
		parts[i].temp += 45.0f;
		sim->part_change_type(i, x, y, sim->rng.chance(1, 2) ? PT_O2 : PT_WATR);
		return 1;
	}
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
			if ((rt == PT_IRON || rt == PT_METL || rt == PT_COPR || rt == PT_BMTL) && sim->rng.chance(1, 18))
			{
				parts[i].temp += 65.0f;
				sim->part_change_type(i, x, y, sim->rng.chance(1, 2) ? PT_O2 : PT_WATR);
				return 1;
			}
		}
	}
	return 0;
}
