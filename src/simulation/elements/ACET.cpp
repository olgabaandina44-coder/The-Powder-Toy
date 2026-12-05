#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_ACET()
{
	Identifier = "DEFAULT_PT_ACET";
	Name = "ACET";
	Colour = 0xE6F7FF_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.7f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.1f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 140;
	Explosive = 1;
	Meltable = 0;
	Hardness = 20;

	Weight = 23;

	HeatConduct = 30;
	Description = "Acetone ((CH3)2CO). Volatile organic solvent (0.784 g/cm3); freezes at -94.7C, boils at +56.1C, dissolves plastics and wax.";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 178.45f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 329.20f;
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
			int rt = TYP(r);
			if ((rt == PT_WAX || rt == PT_MWAX || rt == PT_PLEX || rt == PT_SPNG) && sim->rng.chance(1, 25))
			{
				sim->kill_part(ID(r));
				if (sim->rng.chance(1, 3))
				{
					sim->part_change_type(i, x, y, PT_GAS);
					return 1;
				}
			}
		}
	}
	return 0;
}
